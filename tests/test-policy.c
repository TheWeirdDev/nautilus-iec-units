#include <glib.h>

#include "iec-policy.h"

static void
test_promote_flags (void)
{
  static const struct {
    GFormatSizeFlags in;
    GFormatSizeFlags out;
  } cases[] = {
    { G_FORMAT_SIZE_DEFAULT, G_FORMAT_SIZE_IEC_UNITS },
    { G_FORMAT_SIZE_IEC_UNITS, G_FORMAT_SIZE_IEC_UNITS },
    { G_FORMAT_SIZE_LONG_FORMAT, G_FORMAT_SIZE_LONG_FORMAT | G_FORMAT_SIZE_IEC_UNITS },
    { G_FORMAT_SIZE_ONLY_VALUE, G_FORMAT_SIZE_ONLY_VALUE | G_FORMAT_SIZE_IEC_UNITS },
    { G_FORMAT_SIZE_ONLY_UNIT, G_FORMAT_SIZE_ONLY_UNIT | G_FORMAT_SIZE_IEC_UNITS },
    { G_FORMAT_SIZE_BITS, G_FORMAT_SIZE_BITS },
    { G_FORMAT_SIZE_BITS | G_FORMAT_SIZE_LONG_FORMAT, G_FORMAT_SIZE_BITS | G_FORMAT_SIZE_LONG_FORMAT },
  };
  for (gsize i = 0; i < G_N_ELEMENTS (cases); i++)
    g_assert_cmpint (iec_policy_promote_flags (cases[i].in), ==, cases[i].out);
}

static void
test_parse_toggle_known (void)
{
  static const char *const on[] = { "1", "true", "TRUE", "yes", "On" };
  static const char *const off[] = { "0", "false", "False", "no", "OFF" };
  for (gsize i = 0; i < G_N_ELEMENTS (on); i++) {
    g_assert_true (iec_policy_parse_toggle (on[i], FALSE));
    g_assert_true (iec_policy_parse_toggle (on[i], TRUE));
  }
  for (gsize i = 0; i < G_N_ELEMENTS (off); i++) {
    g_assert_false (iec_policy_parse_toggle (off[i], FALSE));
    g_assert_false (iec_policy_parse_toggle (off[i], TRUE));
  }
}

static void
test_parse_toggle_fallback (void)
{
  g_assert_true (iec_policy_parse_toggle (NULL, TRUE));
  g_assert_false (iec_policy_parse_toggle (NULL, FALSE));
  g_assert_true (iec_policy_parse_toggle ("", TRUE));
  g_assert_false (iec_policy_parse_toggle ("", FALSE));
}

static void
test_parse_toggle_unknown_warns (void)
{
  g_test_expect_message (G_LOG_DOMAIN, G_LOG_LEVEL_WARNING, "*unrecognised toggle value 'maybe'*");
  g_assert_true (iec_policy_parse_toggle ("maybe", TRUE));
  g_test_assert_expected_messages ();

  g_test_expect_message (G_LOG_DOMAIN, G_LOG_LEVEL_WARNING, "*unrecognised toggle value 'maybe'*");
  g_assert_false (iec_policy_parse_toggle ("maybe", FALSE));
  g_test_assert_expected_messages ();
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/policy/promote-flags", test_promote_flags);
  g_test_add_func ("/policy/parse-toggle/known", test_parse_toggle_known);
  g_test_add_func ("/policy/parse-toggle/fallback", test_parse_toggle_fallback);
  g_test_add_func ("/policy/parse-toggle/unknown-warns", test_parse_toggle_unknown_warns);
  return g_test_run ();
}
