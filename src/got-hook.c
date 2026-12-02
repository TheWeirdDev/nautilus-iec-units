#include "got-hook.h"

#include <elf.h>
#include <errno.h>
#include <link.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#if __ELF_NATIVE_CLASS == 64
#define GOT_R_SYM(info) ELF64_R_SYM (info)
#else
#define GOT_R_SYM(info) ELF32_R_SYM (info)
#endif

G_DEFINE_QUARK (got-hook-error-quark, got_hook_error)

typedef struct {
  const GotHookSpec *spec;
  uintptr_t from;
  uintptr_t to;
  const GotHookFn *anchors;
  gsize n_anchors;
  uintptr_t page_size;
  gssize patched;
  GError *error;
} RetargetContext;

typedef struct {
  const ElfW (Sym) *symtab;
  const char *strtab;
  gsize strsz;
} SymbolTable;

typedef struct {
  const guint8 *data;
  gsize size;
  gsize entsize;
  gboolean is_rela;
  gboolean is_jmprel;
} RelocTable;

static GMutex retarget_lock;

static const char *
object_name (const struct dl_phdr_info *info)
{
  return (info->dlpi_name != NULL && info->dlpi_name[0] != '\0') ? info->dlpi_name : "<main>";
}

static gboolean
segment_contains (const struct dl_phdr_info *info, const ElfW (Phdr) *ph, uintptr_t addr)
{
  const uintptr_t start = info->dlpi_addr + ph->p_vaddr;
  return addr >= start && addr - start < ph->p_memsz;
}

static gboolean
object_contains (const struct dl_phdr_info *info, uintptr_t addr)
{
  for (ElfW (Half) i = 0; i < info->dlpi_phnum; i++) {
    const ElfW (Phdr) *ph = &info->dlpi_phdr[i];
    if (ph->p_type == PT_LOAD && segment_contains (info, ph, addr))
      return TRUE;
  }
  return FALSE;
}

/* Current protection of `addr` as established by the dynamic loader, or -1. */
static int
mapped_protection (const struct dl_phdr_info *info, uintptr_t addr)
{
  int prot = -1;
  for (ElfW (Half) i = 0; i < info->dlpi_phnum; i++) {
    const ElfW (Phdr) *ph = &info->dlpi_phdr[i];
    if (!segment_contains (info, ph, addr))
      continue;
    if (ph->p_type == PT_GNU_RELRO)
      return PROT_READ;
    if (ph->p_type == PT_LOAD)
      prot = ((ph->p_flags & PF_R) ? PROT_READ : 0) | ((ph->p_flags & PF_W) ? PROT_WRITE : 0) |
             ((ph->p_flags & PF_X) ? PROT_EXEC : 0);
  }
  return prot;
}

static void
record_error (RetargetContext *ctx, GotHookError code, const char *fmt, ...) G_GNUC_PRINTF (3, 4);

static void
record_error (RetargetContext *ctx, GotHookError code, const char *fmt, ...)
{
  va_list args;
  va_start (args, fmt);
  g_autofree char *message = g_strdup_vprintf (fmt, args);
  va_end (args);

  g_warning ("%s", message);
  if (ctx->error == NULL)
    ctx->error = g_error_new_literal (GOT_HOOK_ERROR, code, message);
}

static gboolean
write_slot (RetargetContext *ctx, const struct dl_phdr_info *info, uintptr_t slot)
{
  const int prot = mapped_protection (info, slot);
  if (prot < 0) {
    record_error (ctx, GOT_HOOK_ERROR_UNMAPPED, "%s: slot %#" G_GINTPTR_MODIFIER "x for %s is not mapped",
                  object_name (info), slot, ctx->spec->symbol);
    return FALSE;
  }

  if (prot & PROT_WRITE) {
    __atomic_store_n ((uintptr_t *) slot, ctx->to, __ATOMIC_SEQ_CST);
    return TRUE;
  }

  void *page = (void *) (slot & ~(ctx->page_size - 1));
  if (mprotect (page, ctx->page_size, prot | PROT_WRITE) != 0) {
    const int err = errno;
    record_error (ctx, GOT_HOOK_ERROR_SYSTEM, "%s: mprotect(+W) failed for %s: %s", object_name (info),
                  ctx->spec->symbol, g_strerror (err));
    return FALSE;
  }

  __atomic_store_n ((uintptr_t *) slot, ctx->to, __ATOMIC_SEQ_CST);

  if (mprotect (page, ctx->page_size, prot) != 0) {
    const int err = errno;
    /* The slot is rewritten, but the page stays writable: report it. */
    record_error (ctx, GOT_HOOK_ERROR_SYSTEM, "%s: failed to restore page protection after patching %s: %s",
                  object_name (info), ctx->spec->symbol, g_strerror (err));
  }
  return TRUE;
}

static void
scan_relocations (RetargetContext *ctx, const struct dl_phdr_info *info, const SymbolTable *syms,
                  const RelocTable *table)
{
  if (table->data == NULL || table->size == 0 || table->entsize == 0)
    return;

  for (gsize off = 0; off + table->entsize <= table->size; off += table->entsize) {
    uintptr_t r_offset;
    gsize sym_index;
    if (table->is_rela) {
      const ElfW (Rela) *r = (const ElfW (Rela) *) (table->data + off);
      r_offset = r->r_offset;
      sym_index = GOT_R_SYM (r->r_info);
    } else {
      const ElfW (Rel) *r = (const ElfW (Rel) *) (table->data + off);
      r_offset = r->r_offset;
      sym_index = GOT_R_SYM (r->r_info);
    }
    if (sym_index == 0)
      continue;

    const ElfW (Word) name_off = syms->symtab[sym_index].st_name;
    if (syms->strsz != 0 && name_off >= syms->strsz)
      continue;
    if (strcmp (syms->strtab + name_off, ctx->spec->symbol) != 0)
      continue;

    const uintptr_t slot = info->dlpi_addr + r_offset;
    if (mapped_protection (info, slot) < 0) {
      g_debug ("%s: skipping unmapped relocation for %s", object_name (info), ctx->spec->symbol);
      continue;
    }

    const uintptr_t current = __atomic_load_n ((const uintptr_t *) slot, __ATOMIC_SEQ_CST);
    if (current == ctx->to)
      continue;

    /* A lazy, not yet resolved PLT slot points back into its own object. */
    const gboolean unresolved_lazy = table->is_jmprel && object_contains (info, current);
    if (current != ctx->from && !unresolved_lazy) {
      g_debug ("%s: leaving %s slot alone, it targets foreign address %#" G_GINTPTR_MODIFIER "x",
               object_name (info), ctx->spec->symbol, current);
      continue;
    }

    if (write_slot (ctx, info, slot)) {
      ctx->patched++;
      g_debug ("%s: retargeted %s slot at %#" G_GINTPTR_MODIFIER "x", object_name (info), ctx->spec->symbol,
               slot);
    }
  }
}

static uintptr_t
dyn_address (const struct dl_phdr_info *info, ElfW (Addr) value)
{
  /* glibc relocates d_ptr in place on most targets; read-only DYNAMIC (vDSO,
   * MIPS, RISC-V) keeps link-time offsets. */
  return value < info->dlpi_addr ? info->dlpi_addr + value : value;
}

static int
retarget_object (struct dl_phdr_info *info, size_t info_size, void *data)
{
  RetargetContext *ctx = data;
  (void) info_size;

  for (gsize i = 0; i < ctx->n_anchors; i++)
    if (object_contains (info, (uintptr_t) ctx->anchors[i]))
      return 0;

  const ElfW (Dyn) *dyn = NULL;
  for (ElfW (Half) i = 0; i < info->dlpi_phnum; i++)
    if (info->dlpi_phdr[i].p_type == PT_DYNAMIC)
      dyn = (const ElfW (Dyn) *) (info->dlpi_addr + info->dlpi_phdr[i].p_vaddr);
  if (dyn == NULL)
    return 0;

  SymbolTable syms = { 0 };
  RelocTable rela = { .is_rela = TRUE, .entsize = sizeof (ElfW (Rela)) };
  RelocTable rel = { .is_rela = FALSE, .entsize = sizeof (ElfW (Rel)) };
  RelocTable jmprel = { .is_jmprel = TRUE };
  ElfW (Sxword) pltrel_kind = 0;

  for (; dyn->d_tag != DT_NULL; dyn++) {
    switch (dyn->d_tag) {
    case DT_SYMTAB: syms.symtab = (const ElfW (Sym) *) dyn_address (info, dyn->d_un.d_ptr); break;
    case DT_STRTAB: syms.strtab = (const char *) dyn_address (info, dyn->d_un.d_ptr); break;
    case DT_STRSZ: syms.strsz = dyn->d_un.d_val; break;
    case DT_RELA: rela.data = (const guint8 *) dyn_address (info, dyn->d_un.d_ptr); break;
    case DT_RELASZ: rela.size = dyn->d_un.d_val; break;
    case DT_RELAENT: rela.entsize = dyn->d_un.d_val; break;
    case DT_REL: rel.data = (const guint8 *) dyn_address (info, dyn->d_un.d_ptr); break;
    case DT_RELSZ: rel.size = dyn->d_un.d_val; break;
    case DT_RELENT: rel.entsize = dyn->d_un.d_val; break;
    case DT_JMPREL: jmprel.data = (const guint8 *) dyn_address (info, dyn->d_un.d_ptr); break;
    case DT_PLTRELSZ: jmprel.size = dyn->d_un.d_val; break;
    case DT_PLTREL: pltrel_kind = (ElfW (Sxword)) dyn->d_un.d_val; break;
    default: break;
    }
  }
  if (syms.symtab == NULL || syms.strtab == NULL)
    return 0;

  jmprel.is_rela = pltrel_kind == DT_RELA;
  jmprel.entsize = jmprel.is_rela ? sizeof (ElfW (Rela)) : sizeof (ElfW (Rel));

  scan_relocations (ctx, info, &syms, &rela);
  scan_relocations (ctx, info, &syms, &rel);
  scan_relocations (ctx, info, &syms, &jmprel);
  return 0;
}

gssize
got_hook_retarget (const GotHookSpec *spec, const GotHookFn *anchors, gsize n_anchors, GError **error)
{
  g_return_val_if_fail (error == NULL || *error == NULL, -1);

  if (spec == NULL || spec->symbol == NULL || spec->symbol[0] == '\0' || spec->from == NULL || spec->to == NULL) {
    g_set_error_literal (error, GOT_HOOK_ERROR, GOT_HOOK_ERROR_INVALID_ARGUMENT,
                         "symbol, source and target must all be set");
    return -1;
  }
  if (n_anchors > 0 && anchors == NULL) {
    g_set_error_literal (error, GOT_HOOK_ERROR, GOT_HOOK_ERROR_INVALID_ARGUMENT, "anchors is NULL");
    return -1;
  }

  const long page_size = sysconf (_SC_PAGESIZE);
  if (page_size <= 0) {
    const int err = errno;
    g_set_error (error, GOT_HOOK_ERROR, GOT_HOOK_ERROR_SYSTEM, "sysconf(_SC_PAGESIZE) failed: %s",
                 g_strerror (err));
    return -1;
  }

  RetargetContext ctx = {
    .spec = spec,
    .from = (uintptr_t) spec->from,
    .to = (uintptr_t) spec->to,
    .anchors = anchors,
    .n_anchors = n_anchors,
    .page_size = (uintptr_t) page_size,
  };

  g_mutex_lock (&retarget_lock);
  dl_iterate_phdr (retarget_object, &ctx);
  g_mutex_unlock (&retarget_lock);

  if (ctx.error != NULL) {
    g_propagate_error (error, ctx.error);
    return -1;
  }
  return ctx.patched;
}
