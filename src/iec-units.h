#pragma once

#include <glib.h>

G_BEGIN_DECLS

/* Feature flag: environment variable controlling activation (default on). */
#define IEC_UNITS_ENV "NAUTILUS_IEC_UNITS"

/* TRUE unless IEC_UNITS_ENV disables the feature. */
gboolean iec_units_requested (void);

/*
 * Makes every currently loaded object (except GLib and this one) use IEC
 * variants of g_format_size(), g_format_size_full() and
 * g_format_size_for_display(). Idempotent; calling it again also covers
 * objects loaded since the previous call. On failure all changes are rolled
 * back. `n_patched` (optional) receives the number of slots rewritten.
 */
gboolean iec_units_enable (gsize *n_patched, GError **error);

/* Restores the original GLib functions. `n_restored` is optional. */
gboolean iec_units_disable (gsize *n_restored, GError **error);

gboolean iec_units_is_enabled (void);

G_END_DECLS
