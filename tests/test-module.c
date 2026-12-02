/* Integration test against the installed artifact: dlopen()s the built
 * Nautilus module and drives it the way Nautilus does. */

#include <glib-object.h>
#include <gmodule.h>
#include <locale.h>

typedef void (*InitializeFn) (GTypeModule *module);
typedef void (*ShutdownFn) (void);
typedef void (*ListTypesFn) (const GType **types, int *num_types);
typedef int (*ActivateFn) (void);

typedef struct {
  GModule *handle;
  InitializeFn initialize;
  ShutdownFn shutdown;
  ListTypesFn list_types;
  ActivateFn activate;
} Module;

static Module
module_open (void)
{
  const char *path = g_getenv ("IEC_MODULE_PATH");
  g_assert_nonnull (path);

  Module m = { .handle = g_module_open (path, G_MODULE_BIND_LOCAL) };
  if (m.handle == NULL)
    g_error ("cannot open %s: %s", path, g_module_error ());

  /* POSIX guarantees object/function pointer interchangeability for dlsym. */
  g_assert_true (g_module_symbol (m.handle, "nautilus_module_initialize", (gpointer *) &m.initialize));
  g_assert_true (g_module_symbol (m.handle, "nautilus_module_shutdown", (gpointer *) &m.shutdown));
  g_assert_true (g_module_symbol (m.handle, "nautilus_module_list_types", (gpointer *) &m.list_types));
  g_assert_true (g_module_symbol (m.handle, "nautilus_iec_units_activate", (gpointer *) &m.activate));
  return m;
}

/* GLib separates value and unit with U+00A0; compare with a plain space. */
static void
assert_formats (gchar *actual, const char *expected)
{
  g_autoptr (GString) normalized = g_string_new_take (actual);
  g_string_replace (normalized, "\u00a0", " ", 0);
  g_assert_cmpstr (normalized->str, ==, expected);
}

static void
child_enabled (void)
{
  Module m = module_open ();
  assert_formats (g_format_size (2048), "2.0 kB");

  m.initialize (NULL);
  const GType *types = NULL;
  int n_types = -1;
  m.list_types (&types, &n_types);
  g_assert_nonnull (types);
  g_assert_cmpint (n_types, ==, 0);
  assert_formats (g_format_size (2048), "2.0 KiB");

  /* Nautilus' module lifecycle: shutdown + close right after listing. */
  m.shutdown ();
  assert_formats (g_format_size (2048), "2.0 KiB");
  g_assert_true (g_module_close (m.handle));
  /* Would crash if the module were unmapped (requires -z nodelete). */
  assert_formats (g_format_size (2048), "2.0 KiB");
  assert_formats (g_format_size_full (3 * 1024 * 1024, G_FORMAT_SIZE_DEFAULT), "3.0 MiB");
}

static void
child_disabled (void)
{
  Module m = module_open ();
  m.initialize (NULL);
  assert_formats (g_format_size (2048), "2.0 kB");
  g_assert_cmpint (m.activate (), ==, 0);
  assert_formats (g_format_size (2048), "2.0 kB");
}

static void
child_activate (void)
{
  Module m = module_open ();
  g_assert_cmpint (m.activate (), ==, 1);
  g_assert_cmpint (m.activate (), ==, 1);
  assert_formats (g_format_size (2048), "2.0 KiB");
}

static void
run_child (const char *path, const char *flag)
{
  g_auto (GStrv) envp = g_get_environ ();
  envp = flag != NULL ? g_environ_setenv (envp, "NAUTILUS_IEC_UNITS", flag, TRUE)
                      : g_environ_unsetenv (envp, "NAUTILUS_IEC_UNITS");
  g_test_trap_subprocess_with_envp (path, (const char *const *) envp, 0, G_TEST_SUBPROCESS_DEFAULT);
  g_test_trap_assert_passed ();
}

static void
test_enabled_default (void)
{
  run_child ("/module/enabled/subprocess", NULL);
}

static void
test_enabled_explicit (void)
{
  run_child ("/module/enabled/subprocess", "1");
}

static void
test_disabled_by_flag (void)
{
  run_child ("/module/disabled/subprocess", "0");
}

static void
test_activate_entry (void)
{
  run_child ("/module/activate/subprocess", NULL);
}

int
main (int argc, char **argv)
{
  setlocale (LC_ALL, "C");
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/module/enabled/default", test_enabled_default);
  g_test_add_func ("/module/enabled/explicit", test_enabled_explicit);
  g_test_add_func ("/module/disabled/by-flag", test_disabled_by_flag);
  g_test_add_func ("/module/activate/entry", test_activate_entry);
  g_test_add_func ("/module/enabled/subprocess", child_enabled);
  g_test_add_func ("/module/disabled/subprocess", child_disabled);
  g_test_add_func ("/module/activate/subprocess", child_activate);
  return g_test_run ();
}
