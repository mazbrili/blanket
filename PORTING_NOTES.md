# Porting notes — Blanket 0.8.0 to Hokku/Cosmoe (x86_64)

Engineering record for the `hokku` branch. `PORT-HOKKU.md` is the short
user-facing summary; this file explains the decisions, traps and verification
behind it.

## Scope

- Target: Hokku/Cosmoe on Linux, **x86_64 only**. No aarch64, no native Haiku
  `.hpkg`, no VitruvianOS `.deb`.
- No GTK4, libadwaita, GStreamer, Python or D-Bus dependency at runtime.
- One source tree, with platform differences behind `-DAPP_COSMOE` and in the
  Makefile branches.
- Before starting, HaikuPorts, GitHub, the Haiku forums and RenkuOS issues were
  searched; no existing Be/Haiku port of Blanket was found.
- The GNOME catalog screenshot was used as a visual reference only and is not
  committed.
- `haiku-compile-inst.md` contains a manual native-Haiku build recipe. It is
  reference material only: the native Haiku build has not been part of the
  tested release scope.

## Architecture

- `src/core/` — model, looping mixer and text settings store; no Be headers, so
  it can be unit-tested on any host (`make test`).
- `src/hokku/` — Ogg Vorbis decoding through `BMediaFile`, generated pink/white
  noise, and the `BSoundPlayer` callback.
- `src/ui/` — `BWindow`/`BView`/`BMenuBar`/`BSlider` UI, dialogs and messages.
- `Blanket.rdef` — app signature, HVIF icon and the 14 upstream `.ogg` files as
  `#\'OGG '` resources with IDs `100`–`113` (`blanket::kFirstSoundResource`).
  The 14 sound icons, the generic wave and the Add icon are `#\'PNG '`
  resources `200`–`215`; they are rasterized 64×64 copies of the upstream
  symbolic SVGs under `data/resources/icons/64x64/emblems/`.
- Settings live at `find_directory(B_USER_SETTINGS_DIRECTORY)/Blanket/settings`,
  i.e. `~/.config/cosmoe/Blanket/settings` on Hokku.

## API traps found during the port

- `BWindow` intercepts `B_QUIT_REQUESTED` before `MessageReceived()`, so posting
  a quit message from the window's message handler never ran. `QuitRequested()`
  now saves settings and posts `B_QUIT_REQUESTED` to `be_app`; this covers both
  Ctrl+Q and the window close button. A GDB backtrace of the stuck app confirmed
  the window thread had exited while the application looper was still waiting.
- The hidden `BFilePanel` owns a second `BWindow`; it is deleted in
  `QuitRequested()` before application teardown.
- On Cosmoe, `entry_ref::name` is a full path, not a leaf. Custom sound names use
  `BPath(&ref).Leaf()`.
- `B_TRANSLATE` needs `-llocalestub`.
- `<AboutWindow.h>` is public in Hokku but private on Haiku; the include is
  conditional on `APP_COSMOE`.
- Shortcuts use `B_COMMAND_KEY` (Ctrl on Linux, Alt on Haiku-family systems).
- Resources are linked into a `.cosmoe_rsrc` ELF section by `obj/Blanket.rsrc.o`;
  stripping the binary at link time is safe.
- An HVIF vertical gradient needs an invertible style transform: AGG's linear
  gradient runs from -64 to +64 in gradient space and the renderer inverts the
  transform. `tools/make-icon.py` rotates that axis onto the icon's y axis;
  reversing the rotation made the icon dark at the top.
- Hokku sets `WM_CLASS` from the app signature (`idumych-Blanket`) and the
  native Wayland `xdg_toplevel` app_id from it too (`x-vnd.idumych.Blanket`).
  Neither is the binary name. The AppImage desktop file must have that app_id
  as its ID and `StartupWMClass=idumych-Blanket`, or docks and application
  menus show a generic icon and do not associate the window with its launcher.
- Hokku ships `PNGTranslator.so` but no `SVGTranslator`, so the tile icons are
  embedded as PNGs and loaded with `BTranslationUtils::GetBitmap('PNG ', id)`.
  They are drawn with `B_OP_ALPHA`/`B_PIXEL_ALPHA` so the transparent margins
  stay transparent. If the translator or a resource is unavailable, `SoundTile`
  falls back to the old first-letter tile rather than drawing nothing.

## Deliberate non-features

- MPRIS/D-Bus media control and desktop portal integration are not ported;
  documented in `PORT-HOKKU.md` and `packaging/description.txt`.
- “Keep playing when closed” and “Inhibit suspension while playing” are stored
  in settings but have no implementation here; closing the window quits.
- Custom sounds are decoded by the media kit, so Ogg Vorbis is the tested
  format.

## Build notes for the porting host (not shipped)

The release build happens in CI on Ubuntu 24.04. The local Ubuntu 22.04 host
needed only environment-level workarounds; **no Hokku source was edited**, and
`/home/yebo/hokku/hokku` remained clean at `d0dee0c8`.

- `CPATH`, `LIBRARY_PATH`, `BISON_PKGDATADIR`, `PYTHONPATH`, `PKG_CONFIG_PATH`
  and `PKG_CONFIG_SYSROOT_DIR` pointed at a staged sysroot.
- Meson flags: `-Dcpp_args` for `cstddef`/`dirent.h`/a local `strlcpy`/`strlcat`
  shim, `-Dc_args` with `-D_GNU_SOURCE` for `mremap`, and `-Dcpp_link_args` for
  `libgraphite2` and `libdatrie`.
- Ubuntu 22.04's `libwayland-dev` is 1.20 but Hokku's Wayland backend requires
  1.22; wayland 1.22 was built locally. The backend also needed `libjpeg` and
  its `jconfig.h` from extracted `.deb`s.
- Before reporting any Hokku bug, reproduce it in Hokku itself and ask first;
  Cosmoe upstream is never contacted.

## Verification performed locally

- `make test` → `core tests passed`.
- Native build against a staged Hokku, both before and after the quit fix.
- X11 smoke (`packaging/appimage/x11-smoke.sh`) → PASS. Openbox on a minimal
  runner may have no theme, so the script creates a private empty theme.
- Wayland smoke (`packaging/appimage/wayland-smoke.sh`) → PASS under headless
  sway. On this proprietary-Nvidia host sway needs
  `SWAY_FLAGS=--unsupported-gpu`; CI does not set it.
- UI interaction under Xvfb: clicking Pause wrote `playing=0`; clicking a tile
  changed its muted state; OCR of the screenshot showed the sound labels.
- Sound tiles now draw the 14 sound icons plus the generic and Add icons from
  embedded PNG resources; pixel analysis of both the direct build and the
  AppImage found icon pixels in all 15 visible tiles and no first-letter
  fallback.
- Menu interaction under Xvfb: the Blanket, Sounds and Presets menus open;
  `About Blanket…` opens the about window; a secondary click on a tile opens
  its context menu.
- `xprop` on the window shows `WM_CLASS(idumych-blanket, idumych-Blanket)`, so
  the desktop entry uses `idumych-Blanket` for `StartupWMClass`; the Wayland
  protocol trace shows `set_app_id("x-vnd.idumych.Blanket")`, so the desktop
  file is named after that ID. Both smoke scripts now fail on a mismatch.
- Ctrl+Q exits cleanly with both fresh and reused settings; the app log stays
  empty.
- A local x86_64 AppImage was built and passed `check-artifact.sh` (10 checks)
  plus both smoke tests. On this host the smoke tests use a copy with the
  binfmt AppImage type byte neutralised: the installed AppImageLauncher claims
  all AppImages and its squashfs reader cannot handle the zstd payload, so it
  fails before the AppImage's own runtime starts. The extracted payload and
  desktop entry are the ones from the artifact.
- `build-appimage.sh` now extracts linuxdeploy and appimagetool with
  `unsquashfs`, using the offset from their ELF section tables. Their bundled
  runtimes failed to self-extract in this container, so CI installs
  `squashfs-tools`.

Not yet done: the exact CI-built AppImage, the release gate and any publication.
The shared release gate still expects an aarch64 AppImage; that check is out of
scope here and is recorded in `release/test-plan.md`.

## Remaining release steps

1. Push `hokku` only after explicit approval.
2. Trigger `appimage.yml` for x86_64 and download that exact artifact.
3. Run both smoke scripts on it, inspect logs, screenshots and `SHA256SUMS`.
4. Write the evidence under `dist/<VERSION>/evidence/` and run the release gate.
5. Stop and wait for a human before tagging or publishing.
