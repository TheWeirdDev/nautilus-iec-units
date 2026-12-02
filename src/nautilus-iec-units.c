/* Nautilus extension entry points. Registers no GTypes: its only effect is
 * switching GLib size formatting to IEC units inside the Nautilus process. */

#include <nautilus-extension.h>

#include "iec-units.h"

/* Returns 1 when active, 0 when disabled by the feature flag, -1 on error. */
int nautilus_iec_units_activate (void);

static int
activate (const char *origin)
{
  if (!iec_units_requested ()) {
    g_info ("%s: disabled via %s", origin, IEC_UNITS_ENV);
    return 0;
  }

  gsize patched = 0;
  g_autoptr (GError) error = NULL;
  if (!iec_units_enable (&patched, &error)) {
    g_warning ("%s: failed to enable IEC size units: %s", origin, error->message);
    return -1;
  }
  g_info ("%s: IEC size units active (%" G_GSIZE_FORMAT " slot(s) retargeted)", origin, patched);
  return 1;
}

int
nautilus_iec_units_activate (void)
{
  return activate ("loader");
}

void
nautilus_module_initialize (GTypeModule *module)
{
  (void) module;
  activate ("nautilus");
}

void
nautilus_module_shutdown (void)
{
  /* Nautilus unloads type-less modules right after listing types. The module
   * is linked with -z nodelete, so the hooks intentionally stay installed. */
  g_debug ("module shutdown: keeping IEC hooks (module is resident)");
}

void
nautilus_module_list_types (const GType **types, int *num_types)
{
  static const GType none[1] = { 0 };
  if (types == NULL || num_types == NULL) {
    g_warning ("nautilus_module_list_types called with NULL output");
    return;
  }
  *types = none;
  *num_types = 0;
}
