# Blanket for Hokku/Cosmoe (Linux)

This branch is a native Be/Haiku API rewrite of Blanket 0.8.0. It uses no GTK,
libadwaita, GStreamer or Python at runtime: the UI is built from `BWindow`,
`BView`, `BSlider`, `BMenuBar` and friends, and the audio comes from Hokku's
`BMediaFile` (Ogg Vorbis) and `BSoundPlayer`.

See [PORTING_NOTES.md](PORTING_NOTES.md) for the decisions, API traps and
verification behind this port.

## Layout

- `src/core/` — portable model, looping mixer and text settings store (no Be headers).
- `src/hokku/` — decoding, noise generation and the sound-player callback.
- `src/ui/` — native UI, dialogs and messages.
- `Blanket.rdef` — app signature, icon and the 14 embedded Ogg files.
- `packaging/appimage/` — AppImage build and X11/Wayland smoke scripts.

## Build and test

Build Hokku (https://github.com/idumych/hokku) into a staging root, then:

```sh
make COSMOE_ROOT=/path/to/hokku-stage/usr
make test
```

`make` leaves the binary at `./Blanket` and the compiled resources at
`obj/Blanket.rsrc.o`. The AppImage is built by
`sh packaging/appimage/build-appimage.sh` on Ubuntu 24.04 (x86_64); CI runs the
same script and smoke-tests the exact artifact it produced on X11 and Wayland.
Aarch64 is out of scope for this port.

## What is different from the GNOME app

- No MPRIS/D-Bus interface: the Be/Haiku API has no equivalent and this port
  does not add a D-Bus dependency. It is a deliberate non-ported feature.
- No desktop portal or libadwaita style: colours, fonts and window decoration
  come from the host's Hokku/Be theme.
- "Keep playing when closed" and "Inhibit suspension while playing" are stored
  in the settings file but have no Be/Haiku API implementation here; closing the
  window quits the app.
- Custom sounds are decoded with the media kit, so they must be in a format
  Hokku can decode (Ogg Vorbis is the tested format).

Everything else — the 14 built-in sounds and noises, per-sound volume, master
volume, play/pause, presets, custom sounds, hide-inactive and settings
persistence — is implemented natively.
