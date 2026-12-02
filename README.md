# nautilus-iec-units

Makes Nautilus show file sizes in IEC units (KiB, MiB, GiB, base 1024) instead of SI units (kB, MB, GB, base 1000). This covers the list-view Size column, the grid captions, the Properties dialog, and the selection summary in the status bar.

## How it works

Nautilus has no setting for this. It formats sizes with GLib's `g_format_size()`, which is always SI. Extension APIs can only add columns, so this is a native extension. When it loads, it walks the loaded ELF objects (`dl_iterate_phdr`). It rewrites relocated slots that point at `g_format_size`, `g_format_size_full` and `g_format_size_for_display` so they point at IEC variants:

- It changes only slots that hold the exact GLib address, or that are still unresolved lazy PLT slots.
- It temporarily removes RELRO protection with `mprotect` and restores it after the write.
- It never touches GLib itself or the extension's own object.
- It leaves bit quantities (`G_FORMAT_SIZE_BITS`) in decimal units.
- The module is linked `-z nodelete`, so the hooks survive Nautilus unloading type-less modules.

## Build & test

```sh
meson setup build
meson test -C build
```

## Install

System-wide, as a native extension (needs root):

```sh
meson setup build --prefix=/usr --buildtype=release
meson compile -C build && sudo meson install -C build
nautilus -q
```

Per-user, with no root. This installs the module plus a nautilus-python loader:

```sh
meson setup build-user -Dinstall_mode=user --prefix="$HOME/.local" --buildtype=release
meson install -C build-user
nautilus -q
```

Arch Linux package (built from this checkout):

```sh
cd packaging/arch && makepkg -si
```

Prebuilt packages are attached to each GitHub release.

## Feature flag

Set `NAUTILUS_IEC_UNITS=0` (or `false`, `no`, `off`) in Nautilus's environment to disable the extension without uninstalling it.

## Limitations

- Libraries that are `dlopen()`ed after the extension loads are not patched. Nautilus's own code is linked at startup, so this does not affect it.
- Linux/glibc ELF only.
