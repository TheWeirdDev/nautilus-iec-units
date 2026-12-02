/* Built three times: lazy PLT, eager PLT (-z now) and GOT-only (-fno-plt).
 * Tests are order-dependent by design: they walk the enable/disable lifecycle. */

#include <glib.h>
#include <locale.h>

#include "iec-units.h"

/* Negative-size output captured while hooked; compared with GLib's after disable. */
static gchar *hooked_negative;

/* GLib separates value and unit with U+00A0; compare with a plain space. */
static void
assert_formats (gchar *actual, const char *expected)
{
  g_autoptr (GString) normalized = g_string_new_take (actual);
  g_string_replace (normalized, "\u00a0", " ", 0);
  g_assert_cmpstr (normalized->str, ==, expected);
}

static void
assert_si (void)
{
  assert_formats (g_format_size (2048), "2.0 kB");
  assert_formats (g_format_size (1000), "1.0 kB");
  assert_formats (g_format_size_full (1536, G_FORMAT_SIZE_DEFAULT), "1.5 kB");
  assert_formats (g_format_size_full (2000, G_FORMAT_SIZE_BITS), "2.0 kbit");
}

static void
assert_iec (void)
{
  assert_formats (g_format_size (2048), "2.0 KiB");
  assert_formats (g_format_size (1000), "1000 bytes");
  assert_formats (g_format_size (1024 * 1024), "1.0 MiB");
  assert_formats (g_format_size (G_GUINT64_CONSTANT (5) << 30), "5.0 GiB");
  assert_formats (g_format_size_full (1536, G_FORMAT_SIZE_DEFAULT), "1.5 KiB");
  assert_formats (g_format_size_full (2048, G_FORMAT_SIZE_LONG_FORMAT), "2.0 KiB (2048 bytes)");
  assert_formats (g_format_size_full (2048, G_FORMAT_SIZE_ONLY_UNIT), "KiB");
  assert_formats (g_format_size_full (2048, G_FORMAT_SIZE_ONLY_VALUE), "2.0");
  /* Bit quantities keep decimal units. */
  assert_formats (g_format_size_full (2000, G_FORMAT_SIZE_BITS), "2.0 kbit");
}

static void
test_baseline (void)
{
  g_assert_false (iec_units_is_enabled ());
  assert_si ();
}

static void
test_enable (void)
{
  gsize patched = 0;
  g_autoptr (GError) error = NULL;
  g_assert_true (iec_units_enable (&patched, &error));
  g_assert_no_error (error);
  g_assert_true (iec_units_is_enabled ());
  /* g_format_size, g_format_size_full, g_format_size_for_display. */
  g_assert_cmpuint (patched, >=, 3);
  assert_iec ();
}

static void
test_never_called_lazy_slot (void)
{
  /* First call of this import happens only after enable: in the lazy build its
   * PLT slot was still unresolved when it got patched. */
  G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  assert_formats (g_format_size_for_display (2048), "2.0 KiB");
  /* Negative sizes are delegated to GLib unchanged (checked in /hook/disable). */
  hooked_negative = g_format_size_for_display (-5);
  g_assert_nonnull (hooked_negative);
  G_GNUC_END_IGNORE_DEPRECATIONS
}

static void
test_enable_idempotent (void)
{
  gsize patched = 42;
  g_autoptr (GError) error = NULL;
  g_assert_true (iec_units_enable (&patched, &error));
  g_assert_no_error (error);
  g_assert_cmpuint (patched, ==, 0);
  assert_iec ();
}

static void
test_disable (void)
{
  gsize restored = 0;
  g_autoptr (GError) error = NULL;
  g_assert_true (iec_units_disable (&restored, &error));
  g_assert_no_error (error);
  g_assert_false (iec_units_is_enabled ());
  g_assert_cmpuint (restored, >=, 3);
  assert_si ();
  G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  assert_formats (g_format_size_for_display (2048), "2.0 KB");
  g_autofree gchar *real_negative = g_format_size_for_display (-5);
  G_GNUC_END_IGNORE_DEPRECATIONS
  g_assert_cmpstr (hooked_negative, ==, real_negative);
  g_clear_pointer (&hooked_negative, g_free);
}

static void
test_reenable (void)
{
  g_autoptr (GError) error = NULL;
  g_assert_true (iec_units_enable (NULL, &error));
  g_assert_no_error (error);
  assert_iec ();
}

int
main (int argc, char **argv)
{
  setlocale (LC_ALL, "C");
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/hook/baseline", test_baseline);
  g_test_add_func ("/hook/enable", test_enable);
  g_test_add_func ("/hook/never-called-lazy-slot", test_never_called_lazy_slot);
  g_test_add_func ("/hook/enable-idempotent", test_enable_idempotent);
  g_test_add_func ("/hook/disable", test_disable);
  g_test_add_func ("/hook/reenable", test_reenable);
  return g_test_run ();
}
