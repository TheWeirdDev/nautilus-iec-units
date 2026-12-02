#pragma once

#include <glib.h>

G_BEGIN_DECLS

/* Flags used in place of the caller's: IEC units unless sizes are in bits. */
GFormatSizeFlags iec_policy_promote_flags (GFormatSizeFlags flags);

/* Parses 1/0, true/false, yes/no, on/off (case-insensitive). NULL or empty
 * yields `fallback`; unknown values log a warning and yield `fallback`. */
gboolean iec_policy_parse_toggle (const char *value, gboolean fallback);

G_END_DECLS
