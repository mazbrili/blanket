#!/bin/sh
# x11-smoke.sh — starts the AppImage on a headless X server (Cosmoe's X11 backend), checks it
# stays up, and saves a screenshot and the app log.
#
#   sh packaging/appimage/x11-smoke.sh <App>-<version>-<arch>.AppImage [OUT_DIR]
#
# The app's window title and process name are taken to start with <App>; set SMOKE_WINDOW
# (start of a window title) and SMOKE_PROCESS (process name) when they don't, e.g.
# SMOKE_WINDOW="VideoLAN Client" SMOKE_PROCESS=vlc, or SMOKE_WINDOW="Untitled" for a
# document app that names its windows after the document. Like SMOKE_ARGS, they come
# from the environment, else from haiku-app.env.
#
# Uses Xvfb with Openbox (without a window manager Cosmoe windows get no focus) and
# ImageMagick's import for the screenshot. Ubuntu: apt-get install --no-install-recommends
# xvfb openbox imagemagick xdotool. Generic beos-app-platforms template: appimage.yml
# runs it after building the x86_64 AppImage.
set -u
APP=$(readlink -f "$1")
# Arguments for the app: SMOKE_ARGS from the environment, else from haiku-app.env in the
# current directory (e.g. a local server address, so the app doesn't reach the internet).
if [ -z "${SMOKE_ARGS+x}" ] && [ -f haiku-app.env ]; then
	SMOKE_ARGS=$(. ./haiku-app.env; printf '%s' "${SMOKE_ARGS:-}")
fi
if [ -z "${SMOKE_WINDOW:-}" ] && [ -f haiku-app.env ]; then
	SMOKE_WINDOW=$(. ./haiku-app.env; printf '%s' "${SMOKE_WINDOW:-}")
fi
if [ -z "${SMOKE_PROCESS:-}" ] && [ -f haiku-app.env ]; then
	SMOKE_PROCESS=$(. ./haiku-app.env; printf '%s' "${SMOKE_PROCESS:-}")
fi
# Hokku derives WM_CLASS from APP_SIG. Docks and application menus use it to
# associate the window with the launcher; a mismatch leaves a generic icon.
if [ -z "${WM_CLASS:-}" ] && [ -f haiku-app.env ]; then
	WM_CLASS=$(. ./haiku-app.env; printf '%s' "${WM_CLASS:-}")
fi
OUT=$(mkdir -p "${2:-x11-smoke}" && cd "${2:-x11-smoke}" && pwd)
DPY=:77
# A minimal runner may have Openbox but no theme package. Give the window
# manager its own home with an empty theme, so it never falls back to the
# missing Clearlooks theme and exits before the app is mapped.
WM_HOME="$OUT/openbox-home"
mkdir -p "$WM_HOME/.config/openbox" "$WM_HOME/.themes/BlanketSmoke/openbox-3"
cat > "$WM_HOME/.config/openbox/rc.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<openbox_config xmlns="http://openbox.org/3.4/rc">
  <theme><name>BlanketSmoke</name></theme>
</openbox_config>
EOF
: > "$WM_HOME/.themes/BlanketSmoke/openbox-3/themerc"
Xvfb $DPY -screen 0 1280x800x24 -nolisten tcp > "$OUT/xvfb.log" 2>&1 &
XPID=$!
for i in $(seq 40); do [ -e /tmp/.X11-unix/X77 ] && break; sleep 0.25; done
[ -e /tmp/.X11-unix/X77 ] || { echo "x11-smoke: Xvfb did not start"; cat "$OUT/xvfb.log"; exit 1; }
HOME="$WM_HOME" DISPLAY=$DPY openbox > "$OUT/wm.log" 2>&1 &
WM=$!
# Start the app only once Openbox manages the display (it then answers EWMH queries). On a
# slow runner a window mapped while the WM is still starting can stay unmapped for good.
for i in $(seq 40); do DISPLAY=$DPY xdotool get_desktop >/dev/null 2>&1 && break; sleep 0.25; done
DISPLAY=$DPY xdotool get_desktop >/dev/null 2>&1 || { echo "x11-smoke: openbox did not start"; cat "$OUT/wm.log"; exit 1; }

# Run the AppImage mounted, as users do, when FUSE is there: an app that only worked
# extracted passed otherwise (Titan found no folder for itself in the read-only mount).
EXTRACT=1
if [ -e /dev/fuse ] && { command -v fusermount3 || command -v fusermount; } >/dev/null 2>&1; then EXTRACT=; fi
echo "starting the AppImage $( [ -n "$EXTRACT" ] && echo extracted || echo mounted )" > "$OUT/run-mode.txt"
HOME_DIR=$(mktemp -d)
env -u WAYLAND_DISPLAY DISPLAY=$DPY COSMOE_BACKEND=x11 ${EXTRACT:+APPIMAGE_EXTRACT_AND_RUN=1} \
	HOME="$HOME_DIR" "$APP" ${SMOKE_ARGS:-} > "$OUT/app.log" 2>&1 &
PID=$!
# Wait for the app's top-level window (up to 60 s; first runs build font caches).
APPNAME=$(basename "$APP" | sed 's/-[0-9].*//')
WINDOW=${SMOKE_WINDOW:-$APPNAME}
PROCESS=${SMOKE_PROCESS:-$APPNAME}
for i in $(seq 60); do
	DISPLAY=$DPY xdotool search --onlyvisible --name "^$WINDOW" >/dev/null 2>&1 && break
	kill -0 $PID 2>/dev/null || break
	sleep 1
done
sleep 3
# Every named window, and which are mapped (visible), for the record
{ echo "visible:"; for w in $(DISPLAY=$DPY xdotool search --onlyvisible --name . 2>/dev/null); do
	echo "  $w $(DISPLAY=$DPY xdotool getwindowname $w 2>/dev/null) $(DISPLAY=$DPY xdotool getwindowgeometry $w 2>/dev/null | tr '\n' ' ')"; done
  echo "all named:"; for w in $(DISPLAY=$DPY xdotool search --name . 2>/dev/null); do
	echo "  $w $(DISPLAY=$DPY xdotool getwindowname $w 2>/dev/null)"; done; } > "$OUT/window-tree.txt" 2>&1
{ for w in $(DISPLAY=$DPY xdotool search --onlyvisible --name "^$WINDOW" 2>/dev/null); do
	DISPLAY=$DPY xprop -id "$w" WM_CLASS WM_NAME; done; } > "$OUT/wm-class.txt" 2>&1 || :
if ! kill -0 $PID 2>/dev/null; then
	wait $PID; status=$?
	echo "x11-smoke: the app exited with status $status"; cat "$OUT/app.log"
	kill $WM $XPID 2>/dev/null; exit 1
fi
echo "x11-smoke: the app is running under X11 ($(uname -m))"
DISPLAY=$DPY timeout 30 import -window root "$OUT/x11-screenshot.png" || echo "x11-smoke: screenshot failed"

# Open the app menu and read it back, so a window that draws but has no usable
# menu does not pass. tesseract-ocr is installed by appimage.yml; a local run
# without it records the screenshot and skips the OCR part.
MENU_OK=1
WID=$(DISPLAY=$DPY xdotool search --onlyvisible --name "^$WINDOW" 2>/dev/null | head -1)
if [ -n "$WID" ]; then
	# xdotool's geometry includes the frame; xwininfo gives the client's
	# absolute origin, where the menu bar starts at (30, 10).
	WX=$(DISPLAY=$DPY xwininfo -id "$WID" | sed -n 's/.*Absolute upper-left X: *//p')
	WY=$(DISPLAY=$DPY xwininfo -id "$WID" | sed -n 's/.*Absolute upper-left Y: *//p')
	WX=${WX:-0}; WY=${WY:-0}
	DISPLAY=$DPY xdotool mousemove "$((WX + 30))" "$((WY + 10))"
	sleep 0.3
	DISPLAY=$DPY xdotool mousedown 1
	sleep 0.15
	DISPLAY=$DPY xdotool mouseup 1
	sleep 1
	DISPLAY=$DPY timeout 30 import -window root "$OUT/menu-screenshot.png" \
		|| MENU_OK=0
	DISPLAY=$DPY xdotool key Escape
	if command -v tesseract >/dev/null 2>&1; then
		tesseract "$OUT/menu-screenshot.png" - --psm 11 2>/dev/null \
			| grep -qi 'Settings' || MENU_OK=0
	else
		echo "x11-smoke: tesseract missing; menu OCR skipped" >> "$OUT/run-mode.txt"
	fi
fi
# Stop the app before the X server, so its log doesn't end with "X connection broken".
# $PID is the AppImage runtime; the app itself is its child, so stop that by name too.
kill $PID 2>/dev/null; pkill -TERM -x "$PROCESS" 2>/dev/null
for i in $(seq 20); do pgrep -x "$PROCESS" >/dev/null || break; sleep 0.25; done
pkill -KILL -x "$PROCESS" 2>/dev/null; kill $WM $XPID 2>/dev/null
ls -l "$OUT"
if ! sed -n '/^visible:/,/^all named:/p' "$OUT/window-tree.txt" | grep -q " $WINDOW"; then
	echo "x11-smoke: no visible window named $WINDOW* appeared:"; cat "$OUT/window-tree.txt"; exit 1
fi
if [ -n "$WM_CLASS" ] && ! grep -qF "$WM_CLASS" "$OUT/wm-class.txt"; then
	echo "x11-smoke: WM_CLASS does not contain $WM_CLASS; launchers will show a generic icon:"
	cat "$OUT/wm-class.txt"; exit 1
fi
if [ "$MENU_OK" -ne 1 ]; then
	echo "x11-smoke: the app menu did not open with a Settings item:"
	[ ! -s "$OUT/menu-screenshot.png" ] || identify "$OUT/menu-screenshot.png" >&2
	exit 1
fi
COLORS=$(identify -format %k "$OUT/x11-screenshot.png" 2>/dev/null || echo 0)
if [ "${COLORS:-0}" -le 1 ]; then
	echo "x11-smoke: the screenshot is blank ($COLORS colour): the window drew nothing"; exit 1
fi
if grep -qiE 'error|assert|crash|segment|abort|exception' "$OUT/app.log"; then
	echo "x11-smoke: problems in the app log:"; grep -iE 'error|assert|crash|segment|abort|exception' "$OUT/app.log"
	exit 1
fi
echo "x11-smoke: PASS"
