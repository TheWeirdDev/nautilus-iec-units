#include <glib.h>

#include "got-hook.h"

static void
dummy_a (void)
{
}

static void
dummy_b (void)
{
}

static void
test_rejects_invalid_spec (void)
{
  const GotHookSpec cases[] = {
    { NULL, dummy_a, dummy_b },
    { "", dummy_a, dummy_b },
    { "g_format_size", NULL, dummy_b },
    { "g_format_size", dummy_a, NULL },
  };
  for (gsize i = 0; i < G_N_ELEMENTS (cases); i++) {
    g_autoptr (GError) error = NULL;
    g_assert_cmpint (got_hook_retarget (&cases[i], NULL, 0, &error), ==, -1);
    g_assert_error (error, GOT_HOOK_ERROR, GOT_HOOK_ERROR_INVALID_ARGUMENT);
  }

  g_autoptr (GError) error = NULL;
  g_assert_cmpint (got_hook_retarget (NULL, NULL, 0, &error), ==, -1);
  g_assert_error (error, GOT_HOOK_ERROR, GOT_HOOK_ERROR_INVALID_ARGUMENT);
}

static void
test_rejects_null_anchors (void)
{
  const GotHookSpec spec = { "g_format_size", dummy_a, dummy_b };
  g_autoptr (GError) error = NULL;
  g_assert_cmpint (got_hook_retarget (&spec, NULL, 1, &error), ==, -1);
  g_assert_error (error, GOT_HOOK_ERROR, GOT_HOOK_ERROR_INVALID_ARGUMENT);
}

static void
test_unknown_symbol_is_noop (void)
{
  const GotHookSpec spec = { "iec_units_symbol_that_does_not_exist", dummy_a, dummy_b };
  g_autoptr (GError) error = NULL;
  g_assert_cmpint (got_hook_retarget (&spec, NULL, 0, &error), ==, 0);
  g_assert_no_error (error);
}

static void
test_foreign_target_untouched (void)
{
  /* This binary imports g_test_run, but its slot does not hold dummy_a. */
  const GotHookSpec spec = { "g_test_run", dummy_a, dummy_b };
  g_autoptr (GError) error = NULL;
  g_assert_cmpint (got_hook_retarget (&spec, NULL, 0, &error), ==, 0);
  g_assert_no_error (error);
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/got-hook/rejects-invalid-spec", test_rejects_invalid_spec);
  g_test_add_func ("/got-hook/rejects-null-anchors", test_rejects_null_anchors);
  g_test_add_func ("/got-hook/unknown-symbol-is-noop", test_unknown_symbol_is_noop);
  g_test_add_func ("/got-hook/foreign-target-untouched", test_foreign_target_untouched);
  return g_test_run ();
}
