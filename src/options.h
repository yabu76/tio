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
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "script.h"
#include "timestamp.h"
#include "alert.h"
#include "tty.h"

typedef enum
{
    INPUT_MODE_NORMAL,
    INPUT_MODE_HEX,
    INPUT_MODE_LINE,
    INPUT_MODE_END,
} input_mode_t;

typedef enum
{
    OUTPUT_MODE_NORMAL,
    OUTPUT_MODE_HEX,
    OUTPUT_MODE_END,
} output_mode_t;

typedef enum
{
    RAW_OFF,
    RAW_ON_DELAY,
    RAW_ON_NODELAY,
} raw_t;

/* Duration and delay constatnts are in microseconds. */
#define DURATION_ROUNDING_UNIT_US 100

/* Send-break-duration constatns
 * value of 0 is treated as a system-dependent duration (250ms–500ms) ref:tcsendbreak(3) */
#define SEND_BREAK_DURATION_US_DEFAULT 0
#define SEND_BREAK_DURATION_US_MAX (3000 * 1000)

/* Rx-buffer-size constants are in KiB. (for serial) */
#define RX_BUFFER_SIZE_KIB_DEFAULT (1U * 1024U)
#define RX_BUFFER_SIZE_KIB_MIN 16U
#define RX_BUFFER_SIZE_KIB_MAX (64U * 1024U)

/* Options */
struct option_t
{
    char *target;
    char *config_filename;
    int baudrate;
    int databits;
    flow_t flow;
    int stopbits;
    parity_t parity;
    int output_delay_us;
    int output_line_delay_us;
    char output_line_delay_char;
    int dtr_pulse_duration_us;
    int rts_pulse_duration_us;
    int cts_pulse_duration_us;
    int dsr_pulse_duration_us;
    int dcd_pulse_duration_us;
    int ri_pulse_duration_us;
    int send_break_duration_us;
    bool no_reconnect;
    bool no_tty_restore;
    auto_connect_t auto_connect;
    bool log;
    bool log_append;
    bool log_strip;
    bool local_echo;
    timestamp_t timestamp;
    timestamp_t log_timestamp;
    char *log_filename;
    char *log_directory;
    char *line_history_directory;
    char *socket;
    int color;
    input_mode_t input_mode;
    output_mode_t output_mode;
    raw_t raw;
    raw_t raw_interactive;
    char prefix_code;
    char prefix_key;
    bool prefix_enabled;
    bool mute;
    bool no_line_history_save;
    bool rs485;
    uint32_t rs485_config_flags;
    int32_t rs485_delay_rts_before_send;
    int32_t rs485_delay_rts_after_send;
    alert_t alert;
    bool complete_profiles;
    char *script_init_filename;
    char *script_socket;
    char *script;
    char *script_filename;
    script_run_t script_run;
    int timestamp_timeout;
    int rx_buffer_size_kib;
    char *exclude_devices;
    char *exclude_drivers;
    char *exclude_tids;
    int hex_n_value;
    bool vt100;
    char *exec;
    char *keymap;
    bool map_i_nl_cr;
    bool map_i_cr_nl;
    bool map_ign_cr;
    bool map_i_ff_escc;
    bool map_i_nl_crnl;
    bool map_i_cr_crnl;
    bool map_o_cr_nl;
    bool map_o_nl_crnl;
    bool map_o_del_bs;
    bool map_o_ltu;
    bool map_o_nulbrk;
    bool map_i_msb2lsb;
    bool map_o_ign_cr;
};

#define KEYMAP_MAX 32
#define KEYMAP_KEY_STR_MAX 7
#define KEYMAP_FUNC_STR_MAX 127

struct keymap_t
{
    char key[KEYMAP_KEY_STR_MAX + 1];
    char func[KEYMAP_FUNC_STR_MAX + 1];
};

extern struct option_t option;
extern struct keymap_t keymaps[KEYMAP_MAX];

void options_print(void);

void options_parse(int argc, char *argv[]);
void options_parse_final(int argc, char *argv[]);

int option_floated_milli_to_micro(double milli, int *value, int min, int max, int unit);
int option_string_to_integer(const char *string, int *value, const char *desc, int min, int max);

void option_parse_flow(const char *arg, flow_t *flow);
void option_parse_parity(const char *arg, parity_t *parity);

void option_parse_output_mode(const char *arg, output_mode_t *mode);
void option_parse_input_mode(const char *arg, input_mode_t *mode);
void option_parse_raw(const char *arg, raw_t *raw);

void option_parse_output_line_delay_char(const char *arg);
void option_parse_line_pulse_duration(const char *arg);
void option_parse_script_run(const char *arg, script_run_t *script_run);
void option_parse_alert(const char *arg, alert_t *alert);

void option_parse_auto_connect(const char *arg, auto_connect_t *auto_connect);
const char *option_auto_connect_state_to_string(auto_connect_t strategy);

void option_parse_timestamp(const char *arg, timestamp_t *timestamp);
const char* option_timestamp_format_to_string(timestamp_t timestamp);

void option_parse_mappings(const char *map);
void option_parse_key_mappings(const char *keymap);

const char* option_raw_to_string(raw_t raw);

void keymaps_print(const char *title, int indent);

timestamp_t get_concrete_log_timestamp(void);

