# Release test plan (x86_64 Linux only)

`PLATFORMS="linux"` and the AppImage workflow builds only x86_64. The exact
AppImage uploaded by `appimage.yml` is tested locally under Xvfb; the same CI
run must also pass its X11 and Wayland smoke tests.

## Checks

| Check | PASS condition | Evidence |
|---|---|---|
| `install` | `check-artifact.sh appimage FILE` prints `CHECKS PASSED`, and the file is the CI artifact named in `ci-run:` | `linux.txt` |
| `attrs` | `strings -a` of the extracted `usr/bin/Blanket` contains `application/x-vnd.idumych.Blanket` | `linux.txt` |
| `launch` | OCR of the X11 screenshot shows `Blanket` and at least one sound title such as `Rain` | `linux-screen.txt` |
| `icon` | The extracted AppDir has `usr/share/icons/hicolor/256x256/apps/blanket.png`; the desktop entry ID is `x-vnd.idumych.Blanket.desktop` and points to `Icon=blanket` | `linux.txt` |
| `menu` (X11) | `x11-smoke.sh` checks `WM_CLASS` contains `idumych-Blanket` and that clicking the Blanket menu exposes a `Settings` item | `wm-class.txt` + `menu-screenshot.png` |
| `menu` (Wayland) | `wayland-smoke.sh` checks `set_app_id("x-vnd.idumych.Blanket")`, matching the desktop file ID | `app-id.txt` + `wayland-debug.log` |
| `sound-tiles` | Clicking a tile changes its slider/muted state; the saved settings file shows that sound's `muted` value flip | screenshot + settings dump |
| `playback-controls` | Clicking `Pause` changes the button label to `Play` and the saved settings file shows `playing=0` | screenshot + settings dump |
| `log-clean` | The app's stdout/stderr log has no error, assert, crash, segment, abort or exception line | `linux-app.log` |
| `quit` | `Ctrl+Q` makes the `Blanket` process disappear within 10 seconds | command output in `linux.txt` |
| `wayland` | `wayland-screenshot.png` shows the app window and `app.log` is clean | CI artifact + `linux-wayland.log` |

## Evidence files

`dist/<VERSION>/evidence/` holds `linux.txt`, `linux-app.log`,
`linux-screen.txt`, `linux-wayland.log` and `SHA256SUMS`, as described in
`beos-app-platforms/references/release-test.md`. The shared release gate also
expects an aarch64 AppImage; that check is out of scope for this port and is
recorded as such in the release notes.
