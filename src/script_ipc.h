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
#pragma once

#include <sys/select.h>

void script_ipc_init(void);
void script_ipc_configure(void);
void script_ipc_exit(void);
int script_ipc_add_fds(fd_set *readfds, fd_set *writefds);
void script_ipc_handle_events(fd_set *readfds, fd_set *writefds);
void script_ipc_dispatch(void);
int script_ipc_send(int client_id, const char *message, unsigned long length);
int script_ipc_broadcast(const char *message, unsigned long length);
