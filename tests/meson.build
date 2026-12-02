test_env = environment({'LC_ALL': 'C', 'G_DEBUG': 'fatal-criticals'})
test_env.unset('NAUTILUS_IEC_UNITS')

# Shared copy of the core so the hook code lives outside the test executables
# (the object holding the replacements is always excluded from retargeting).
core_shared = shared_library(
  'iec-core-test',
  link_whole: core,
  dependencies: [glib, dl],
)
core_shared_dep = declare_dependency(
  link_with: core_shared,
  include_directories: core_inc,
  dependencies: glib,
)

test(
  'policy',
  executable('test-policy', 'test-policy.c', link_with: core, include_directories: core_inc, dependencies: glib),
  env: test_env,
)

test(
  'got-hook',
  executable('test-got-hook', 'test-got-hook.c', dependencies: core_shared_dep),
  env: test_env,
)

hook_variants = {
  'lazy-plt': {'c': ['-fplt'], 'l': ['-Wl,-z,lazy']},
  'now-plt': {'c': ['-fplt'], 'l': ['-Wl,-z,now', '-Wl,-z,relro']},
  'no-plt': {'c': ['-fno-plt'], 'l': ['-Wl,-z,now', '-Wl,-z,relro']},
}
foreach name, flags : hook_variants
  test(
    'hook-' + name,
    executable(
      'test-hook-' + name,
      'test-hook.c',
      c_args: flags['c'],
      link_args: flags['l'],
      dependencies: core_shared_dep,
    ),
    env: test_env,
  )
endforeach

module_env = test_env
module_env.set('IEC_MODULE_PATH', module.full_path())
test(
  'module',
  executable('test-module', 'test-module.c', dependencies: [glib, gobject, gmodule]),
  env: module_env,
  depends: module,
)

python = find_program('python3', required: false)
if python.found()
  test(
    'loader',
    python,
    args: ['-I', files('test_loader.py'), loader, module.full_path()],
    env: test_env,
    depends: module,
  )
endif
