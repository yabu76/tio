/*
 * tio - a serial device I/O tool
 *
 * Copyright (c) 2014-2022  Martin Lund
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "options.h"
#include "print.h"
#include "script.h"
#include "script_ipc.h"

#define SCRIPT_IPC_MAX_CLIENTS 16
#define SCRIPT_IPC_MESSAGE_MAX (64 * 1024)
#define SCRIPT_IPC_QUEUE_SIZE 32

typedef struct
{
    int fd;
    int id;
    char input[SCRIPT_IPC_MESSAGE_MAX];
    size_t input_length;
    char output[SCRIPT_IPC_MESSAGE_MAX];
    size_t output_length;
    size_t output_offset;
} script_ipc_client_t;

typedef struct
{
    int client_id;
    char *message;
} script_ipc_message_t;

static int listen_fd = -1;
static int next_client_id = 1;
static bool socket_path_created = false;
static const char *socket_path = NULL;
static script_ipc_client_t clients[SCRIPT_IPC_MAX_CLIENTS];
static script_ipc_message_t message_queue[SCRIPT_IPC_QUEUE_SIZE];
static size_t queue_head;
static size_t queue_tail;
static size_t queue_count;

static void script_ipc_cleanup(void);

static void client_close(script_ipc_client_t *client)
{
    if (client->fd >= 0)
    {
        close(client->fd);
    }
    client->fd = -1;
    client->id = 0;
    client->input_length = 0;
    client->output_length = 0;
    client->output_offset = 0;
}

static script_ipc_client_t *client_by_id(int client_id)
{
    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        if (clients[i].fd >= 0 && clients[i].id == client_id) {
            return &clients[i];
        }
    }
    return NULL;
}

static void queue_message(int client_id, const char *message, size_t length)
{
    if (queue_count == SCRIPT_IPC_QUEUE_SIZE)
    {
        tio_warning_printf("IPC message queue is full; dropping message\n");
        return;
    }

    char *copy = malloc(length + 1);
    if (copy == NULL)
    {
        tio_warning_printf("Could not allocate IPC message\n");
        return;
    }
    memcpy(copy, message, length);
    copy[length] = '\0';

    message_queue[queue_tail].client_id = client_id;
    message_queue[queue_tail].message = copy;
    queue_tail = (queue_tail + 1) % SCRIPT_IPC_QUEUE_SIZE;
    queue_count++;
}

static void client_read(script_ipc_client_t *client)
{
    char buffer[4096];
    ssize_t length = recv(client->fd, buffer, sizeof(buffer), 0);
    if (length == 0)
    {
        client_close(client);
        return;
    }
    if (length < 0)
    {
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            client_close(client);
        }
        return;
    }

    for (ssize_t i = 0; i < length; ++i)
    {
        if (buffer[i] == '\n')
        {
            size_t message_length = client->input_length;
            if (message_length > 0 && client->input[message_length - 1] == '\r')
            {
                message_length--;
            }
            if (message_length > 0)
            {
                queue_message(client->id, client->input, message_length);
            }
            client->input_length = 0;
        }
        else
        {
            if (buffer[i] == '\0')
            {
                tio_warning_printf("IPC message contains NUL; disconnecting client\n");
                client_close(client);
                return;
            }
            if (client->input_length >= sizeof(client->input))
            {
                tio_warning_printf("IPC message exceeds maximum size; disconnecting client\n");
                client_close(client);
                return;
            }
            client->input[client->input_length++] = buffer[i];
        }
    }
}

static void client_write(script_ipc_client_t *client)
{
    while (client->output_offset < client->output_length)
    {
#if defined(SO_NOSIGPIPE) && !defined(MSG_NOSIGNAL)
        ssize_t sent = send(client->fd, client->output + client->output_offset,
                            client->output_length - client->output_offset, 0);
#else
        ssize_t sent = send(client->fd, client->output + client->output_offset,
                            client->output_length - client->output_offset, MSG_NOSIGNAL);
#endif
        if (sent > 0)
        {
            client->output_offset += (size_t)sent;
            continue;
        }
        if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
        {
            return;
        }
        client_close(client);
        return;
    }
    client->output_length = 0;
    client->output_offset = 0;
}

static void accept_client(void)
{
    int fd = accept(listen_fd, NULL, NULL);
    if (fd < 0)
    {
        return;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (fd >= FD_SETSIZE || flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        close(fd);
        return;
    }
#if defined(SO_NOSIGPIPE) && !defined(MSG_NOSIGNAL)
    int no_sigpipe = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof(no_sigpipe));
#endif

    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        if (clients[i].fd < 0)
        {
            clients[i].fd = fd;
            clients[i].id = next_client_id++;
            clients[i].input_length = 0;
            clients[i].output_length = 0;
            clients[i].output_offset = 0;
            return;
        }
    }
    close(fd);
}

void script_ipc_init(void)
{
    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        clients[i].fd = -1;
    }
}


void script_ipc_configure(void)
{
    struct sockaddr_un address;
    mode_t old_umask;

    if (option.script_socket == NULL)
    {
        return;
    }

    if (strlen(option.script_socket) >= sizeof(address.sun_path))
    {
        tio_error_printf("Script socket path is too long\n");
        exit(EXIT_FAILURE);
    }

    if (strncmp(option.script_socket, "unix:", 5) != 0)
    {
        tio_error_printf("%s: Invalid script-socket scheme, must be prefixed with 'unix:'", option.socket);
        exit(EXIT_FAILURE);
    }

    socket_path = option.script_socket + 5;

    listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd < 0)
    {
        tio_error_printf("Could not create script socket (%s)\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, socket_path);
    old_umask = umask(0077);
    int status = bind(listen_fd, (struct sockaddr *)&address, sizeof(address));
    umask(old_umask);
    if (status < 0)
    {
        tio_error_printf("Failed to bind to script socket %s (%s)\n",
                         socket_path, strerror(errno));
        exit(EXIT_FAILURE);
    }

    socket_path_created = true;

    if (listen(listen_fd, SCRIPT_IPC_MAX_CLIENTS) < 0)
    {
        tio_error_printf("Failed to listen on script socket %s (%s)\n",
                         socket_path, strerror(errno));
        close(listen_fd);
        listen_fd = -1;
        unlink(socket_path);
        socket_path_created = false;
        exit(EXIT_FAILURE);
    }

    int flags = fcntl(listen_fd, F_GETFL, 0);
    if (listen_fd >= FD_SETSIZE || flags < 0 || fcntl(listen_fd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        tio_error_printf("Could not configure script socket (%s)\n", strerror(errno));
        script_ipc_cleanup();
        exit(EXIT_FAILURE);
    }

    /* Add tty exit handler */
    atexit(&script_ipc_exit);
}

static void script_ipc_cleanup(void)
{
    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        client_close(&clients[i]);
    }
    if (listen_fd >= 0)
    {
        close(listen_fd);
        listen_fd = -1;
    }
    if (socket_path_created && option.script_socket != NULL)
    {
        unlink(socket_path);
        socket_path_created = false;
    }
    while (queue_count > 0)
    {
        free(message_queue[queue_head].message);
        queue_head = (queue_head + 1) % SCRIPT_IPC_QUEUE_SIZE;
        queue_count--;
    }
}

void script_ipc_exit(void)
{
    if (socket_path_created && option.script_socket != NULL)
    {
        unlink(socket_path);
        socket_path_created = false;
    }
}

int script_ipc_add_fds(fd_set *readfds, fd_set *writefds)
{
    int maxfd = -1;
    if (listen_fd >= 0)
    {
        FD_SET(listen_fd, readfds);
        maxfd = listen_fd;
    }
    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        if (clients[i].fd >= 0)
        {
            FD_SET(clients[i].fd, readfds);
            if (clients[i].output_offset < clients[i].output_length)
            {
                FD_SET(clients[i].fd, writefds);
            }
            if (clients[i].fd > maxfd)
            {
                maxfd = clients[i].fd;
            }
        }
    }
    return maxfd;
}

void script_ipc_handle_events(fd_set *readfds, fd_set *writefds)
{
    if (listen_fd >= 0 && FD_ISSET(listen_fd, readfds))
    {
        accept_client();
    }
    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        if (clients[i].fd < 0)
        {
            continue;
        }
        if (FD_ISSET(clients[i].fd, readfds))
        {
            client_read(&clients[i]);
        }
        if (clients[i].fd >= 0 && FD_ISSET(clients[i].fd, writefds))
        {
            client_write(&clients[i]);
        }
    }
}

void script_ipc_dispatch(void)
{
    while (queue_count > 0)
    {
        script_ipc_message_t message = message_queue[queue_head];
        queue_head = (queue_head + 1) % SCRIPT_IPC_QUEUE_SIZE;
        queue_count--;
        script_ipc_on_message(message.client_id, message.message);
        free(message.message);
    }
}

int script_ipc_send(int client_id, const char *message, unsigned long length)
{
    script_ipc_client_t *client = client_by_id(client_id);
    if (client == NULL || message == NULL || length == 0 || length > SCRIPT_IPC_MESSAGE_MAX - 1 ||
        memchr(message, '\n', length) != NULL || memchr(message, '\r', length) != NULL)
    {
        return -1;
    }
    if (client->output_offset > 0)
    {
        memmove(client->output, client->output + client->output_offset,
                client->output_length - client->output_offset);
        client->output_length -= client->output_offset;
        client->output_offset = 0;
    }
    if (client->output_length + length + 1 > sizeof(client->output))
    {
        return -1;
    }
    memcpy(client->output + client->output_length, message, length);
    client->output_length += length;
    client->output[client->output_length++] = '\n';
    return 0;
}

int script_ipc_broadcast(const char *message, unsigned long length)
{
    int sent = 0;
    for (int i = 0; i < SCRIPT_IPC_MAX_CLIENTS; ++i)
    {
        if (clients[i].fd >= 0 && script_ipc_send(clients[i].id, message, length) == 0)
        {
            sent++;
        }
    }
    return sent;
}
