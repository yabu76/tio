# Generate version header
version_h = vcs_tag(command : ['git', 'describe', '--tags', '--always', '--dirty'],
                        input : 'version.h.in',
                        output :'version.h',
                        replace_string:'@VERSION@')

config_h = configuration_data()
config_h.set('BAUDRATE_CASES', baudrate_cases)
configure_file(output: 'config.h', configuration: config_h)

# Generate embedded lua script header
lua = find_program('luajit', 'lua', 'lua5.4', 'lua5.3', 'lua5.2', 'lua5.1', required: true)

script_init_h = custom_target(
  'script-init-header',
  input: 'script_init.lua',
  output: 'script_init.h',
  command: [
    lua,
    files('embed_lua.lua'),
    '@INPUT@',
    '@OUTPUT@',
  ],
)

tio_sources = [
  'error.c',
  'log.c',
  'main.c',
  'options.c',
  'misc.c',
  'tty.c',
  'serial_rx.c',
  'serial_signal.c',
  'print.c',
  'configfile.c',
  'signals.c',
  'socket.c',
  'setspeed.c',
  'rs485.c',
  'timestamp.c',
  'alert.c',
  'xymodem.c',
  'script.c',
  'script_ipc.c',
  'fs.c',
  'readline.c',
  script_init_h,
  version_h
]

tio_dep = [
  dependency('threads', required: true),
  dependency('glib-2.0', required: true),
]

use_luajit = get_option('use_luajit')
if use_luajit
  foreach name: ['luajit', 'luajit-5.1']
    luajit_dep = dependency(name, version: '>=2.1', required: false)
    if luajit_dep.found()
      break
    endif
  endforeach
endif
if not (use_luajit and luajit_dep.found())
  foreach name: ['lua-5.4', 'lua-5.3', 'lua-5.2', 'lua-5.1', 'lua']
    lua_dep = dependency(name, version: '>=5.1', required: false)
    if lua_dep.found()
      break
    endif
  endforeach
endif
if use_luajit and luajit_dep.found()
  tio_dep += [luajit_dep]
elif lua_dep.found()
  tio_dep += [lua_dep]
else
  error('Lua could not be found!')
endif

if host_machine.system() == 'darwin'
  iokit_dep = dependency('appleframeworks', modules: ['IOKit'], required: true)
  corefoundation_dep = dependency('appleframeworks', modules: ['CoreFoundation'], required: true)
  tio_dep += [iokit_dep, corefoundation_dep]
endif

if host_machine.system() == 'haiku'
  network_dep = meson.get_compiler('c').find_library('network', required:true)
  tio_dep += [network_dep]
endif

tio_c_args = ['-Wshadow','-Wno-unused-result']

if enable_setspeed2
  tio_c_args += '-DHAVE_TERMIOS2'
endif

if enable_iossiospeed
  tio_c_args += '-DHAVE_IOSSIOSPEED'
endif

if enable_rs485
  tio_c_args += '-DHAVE_RS485'
endif

if use_luajit and luajit_dep.found()
  tio_c_args += '-DUSE_LUAJIT'
endif

tio_exe = executable('tio',
  tio_sources,
  c_args: tio_c_args,
  dependencies: tio_dep,
  install: true )

python3 = find_program('python3', required: false)
if python3.found()
  test('e2e', python3,
    args: [files('../tests/e2e_test.py'), tio_exe],
    timeout: 60)
endif

subdir('bash-completion')
