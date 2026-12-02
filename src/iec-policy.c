#include "iec-policy.h"

GFormatSizeFlags
iec_policy_promote_flags (GFormatSizeFlags flags)
{
  /* Bit rates are conventionally decimal (kb/s, Mb/s); keep them untouched. */
  if (flags & G_FORMAT_SIZE_BITS)
    return flags;
  return flags | G_FORMAT_SIZE_IEC_UNITS;
}

static gboolean
matches_any (const char *value, const char *const *candidates, gsize n)
{
  for (gsize i = 0; i < n; i++)
    if (g_ascii_strcasecmp (value, candidates[i]) == 0)
      return TRUE;
  return FALSE;
}

gboolean
iec_policy_parse_toggle (const char *value, gboolean fallback)
{
  static const char *const truthy[] = { "1", "true", "yes", "on" };
  static const char *const falsy[] = { "0", "false", "no", "off" };

  if (value == NULL || value[0] == '\0')
    return fallback;
  if (matches_any (value, truthy, G_N_ELEMENTS (truthy)))
    return TRUE;
  if (matches_any (value, falsy, G_N_ELEMENTS (falsy)))
    return FALSE;

  g_warning ("unrecognised toggle value '%s', using default (%s)", value, fallback ? "on" : "off");
  return fallback;
}
