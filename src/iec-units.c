#include "iec-units.h"

#include "got-hook.h"
#include "iec-policy.h"

/*
 * The replacements call GLib directly. This object is always excluded from
 * retargeting (see `anchors`), so those calls reach the real implementation.
 */

static gchar *
iec_format_size (guint64 size)
{
  return g_format_size_full (size, G_FORMAT_SIZE_IEC_UNITS);
}

static gchar *
iec_format_size_full (guint64 size, GFormatSizeFlags flags)
{
  return g_format_size_full (size, iec_policy_promote_flags (flags));
}

G_GNUC_BEGIN_IGNORE_DEPRECATIONS

static gchar *
iec_format_size_for_display (goffset size)
{
  if (size < 0)
    return g_format_size_for_display (size);
  return g_format_size_full ((guint64) size, G_FORMAT_SIZE_IEC_UNITS);
}

typedef struct {
  const char *symbol;
  GotHookFn original;
  GotHookFn replacement;
} HookEntry;

static const HookEntry hooks[] = {
  { "g_format_size", (GotHookFn) g_format_size, (GotHookFn) iec_format_size },
  { "g_format_size_full", (GotHookFn) g_format_size_full, (GotHookFn) iec_format_size_full },
  { "g_format_size_for_display", (GotHookFn) g_format_size_for_display, (GotHookFn) iec_format_size_for_display },
};

G_GNUC_END_IGNORE_DEPRECATIONS

/* Never touch this object (would make the replacements recurse) nor GLib. */
static const GotHookFn anchors[] = {
  (GotHookFn) iec_format_size,
  (GotHookFn) g_format_size_full,
};

static GMutex state_lock;
static gboolean enabled;

static gboolean
retarget_all (gboolean forward, gsize *n_total, GError **error)
{
  gsize total = 0;
  for (gsize i = 0; i < G_N_ELEMENTS (hooks); i++) {
    const GotHookSpec spec = {
      .symbol = hooks[i].symbol,
      .from = forward ? hooks[i].original : hooks[i].replacement,
      .to = forward ? hooks[i].replacement : hooks[i].original,
    };
    const gssize n = got_hook_retarget (&spec, anchors, G_N_ELEMENTS (anchors), error);
    if (n < 0) {
      g_prefix_error (error, "retargeting %s: ", spec.symbol);
      return FALSE;
    }
    total += (gsize) n;
  }
  if (n_total != NULL)
    *n_total = total;
  return TRUE;
}

gboolean
iec_units_requested (void)
{
  return iec_policy_parse_toggle (g_getenv (IEC_UNITS_ENV), TRUE);
}

gboolean
iec_units_enable (gsize *n_patched, GError **error)
{
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  g_mutex_lock (&state_lock);
  gsize patched = 0;
  const gboolean ok = retarget_all (TRUE, &patched, error);
  if (ok) {
    enabled = TRUE;
    g_debug ("IEC size units enabled, %" G_GSIZE_FORMAT " slot(s) retargeted", patched);
    if (n_patched != NULL)
      *n_patched = patched;
  } else {
    g_autoptr (GError) rollback_error = NULL;
    if (!retarget_all (FALSE, NULL, &rollback_error))
      g_critical ("rollback after failed enable also failed: %s", rollback_error->message);
    enabled = FALSE;
  }
  g_mutex_unlock (&state_lock);
  return ok;
}

gboolean
iec_units_disable (gsize *n_restored, GError **error)
{
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  g_mutex_lock (&state_lock);
  gsize restored = 0;
  const gboolean ok = retarget_all (FALSE, &restored, error);
  if (ok) {
    enabled = FALSE;
    g_debug ("IEC size units disabled, %" G_GSIZE_FORMAT " slot(s) restored", restored);
    if (n_restored != NULL)
      *n_restored = restored;
  }
  g_mutex_unlock (&state_lock);
  return ok;
}

gboolean
iec_units_is_enabled (void)
{
  g_mutex_lock (&state_lock);
  const gboolean value = enabled;
  g_mutex_unlock (&state_lock);
  return value;
}
