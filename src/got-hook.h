#pragma once

#include <glib.h>

G_BEGIN_DECLS

#define GOT_HOOK_ERROR (got_hook_error_quark ())

typedef enum {
  GOT_HOOK_ERROR_INVALID_ARGUMENT,
  GOT_HOOK_ERROR_SYSTEM,
  GOT_HOOK_ERROR_UNMAPPED,
} GotHookError;

GQuark got_hook_error_quark (void);

/* Generic, type-erased function pointer. */
typedef void (*GotHookFn) (void);

typedef struct {
  const char *symbol; /* imported symbol name, e.g. "g_format_size" */
  GotHookFn from;     /* slot value to replace */
  GotHookFn to;       /* new slot value */
} GotHookSpec;

/*
 * Rewrites every relocated slot (GOT / PLT GOT / data pointer) in the
 * currently loaded ELF objects that references `spec->symbol` and holds
 * `spec->from`, so that it holds `spec->to`. Unresolved lazy PLT slots for the
 * symbol are rewritten as well.
 *
 * Objects containing any address in `anchors` are left untouched (use this to
 * exclude the object holding the replacement and the one defining the symbol).
 *
 * Thread-safe. Returns the number of slots rewritten, or -1 on error; on error
 * slots processed before the failure remain rewritten.
 */
gssize got_hook_retarget (const GotHookSpec *spec,
                          const GotHookFn *anchors,
                          gsize n_anchors,
                          GError **error);

G_END_DECLS
