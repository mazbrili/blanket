#!/bin/sh
# build-appimage.sh — the app for x86_64 Linux desktops, as an AppImage,
# using Hokku (https://github.com/idumych/hokku, a fork of Cosmoe), the Haiku API as a
# library on X11 and Wayland. Generic beos-app-platforms template: app-specific values
# come from haiku-app.env.
#
#   sh packaging/appimage/build-appimage.sh
#
# Run it in CI (.github/workflows/appimage.yml, Ubuntu 24.04), not on a
# rolling-release host: the AppImage needs the oldest glibc it should run on.
# It builds for the machine it runs on (uname -m); aarch64 is out of scope.
# Builds Hokku into .cosmoe/ (unless COSMOE_STAGE points
# at a DESTDIR install of it made with --prefix=/usr --libdir=lib), builds
# the app against it, bundles both with linuxdeploy, packs with appimagetool.
set -eu
cd "$(dirname "$0")/../.."
ROOT=$(pwd)
. ./haiku-app.env

# Which Cosmoe to build: Hokku, the fork with fixes for freestanding Haiku/Renku app ports
# (pointer events, tooltips, font styles). haiku-app.env may override COSMOE_REPO (owner/name
# on GitHub) and COSMOE_TAG (a tag or branch), e.g. to try upstream haydentech/cosmoe.
COSMOE_REPO=${COSMOE_REPO:-idumych/hokku}
COSMOE_TAG=${COSMOE_TAG:-hokku}
LINUXDEPLOY_TAG=1-alpha-20251107-1
APPIMAGETOOL_TAG=1.9.1
[ "$(uname -m)" = x86_64 ] || { echo "build-appimage: only x86_64 is supported ($(uname -m))" >&2; exit 1; }
ARCH=x86_64

WORK="$ROOT/.cosmoe"
OUT="$ROOT/${APP_NAME}-${VERSION}-${ARCH}.AppImage"
mkdir -p "$WORK/tools"

# 1. Cosmoe
if [ -z "${COSMOE_STAGE:-}" ]; then
	COSMOE_STAGE="$WORK/stage"
	if [ ! -f "$COSMOE_STAGE/usr/lib/libbe.so" ]; then
		[ -d "$WORK/src" ] || git clone --depth 1 --branch "$COSMOE_TAG" \
			"https://github.com/$COSMOE_REPO.git" "$WORK/src"
		# Hokku's enable_apps=false leaves out its own apps and their catalogs:
		# the AppImage needs only the libraries, add-ons and data.
		NOAPPS=""
		grep -q enable_apps "$WORK/src/meson_options.txt" 2>/dev/null && NOAPPS="-Denable_apps=false"
		meson setup "$WORK/build" "$WORK/src" --prefix=/usr --libdir=lib \
			--buildtype=release -Denable_unit_test_compile=false $NOAPPS
		ninja -C "$WORK/build"
		DESTDIR="$COSMOE_STAGE" meson install -C "$WORK/build" --no-rebuild
	fi
fi
CROOT="$COSMOE_STAGE/usr"

# 2. The app. Strip at link time; Cosmoe resources live in an allocated
#    .cosmoe_rsrc section, which stripping keeps.
make clean >/dev/null
make COSMOE_ROOT="$CROOT" LDFLAGS="${LDFLAGS:-} -s"
[ -z "${TEST_CMD:-}" ] || sh -c "$TEST_CMD"

# 3. AppDir
APPDIR="$ROOT/obj/AppDir"
DOC="$APPDIR/usr/share/doc/$APP_CMD"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" "$APPDIR/usr/share/cosmoe" \
	"$APPDIR/usr/share/fonts/noto" "$APPDIR/etc/fonts" "$DOC"
install -m 0755 "$APP_NAME" "$APPDIR/usr/bin/$APP_NAME"
# Files the app runs or reads besides itself (haiku-app.env APPIMAGE_EXTRA_FILES,
# "source:dest" pairs, dest relative to the AppDir, e.g. a helper tool and its
# library in usr/lib/<app>). One whose source wasn't built on this architecture
# is left out, with a note.
for pair in ${APPIMAGE_EXTRA_FILES:-}; do
	src=${pair%%:*}; dst=${pair#*:}
	if [ -e "$src" ]; then install -D -m 0755 "$src" "$APPDIR/$dst"
	else echo "build-appimage: $src not built here; $dst left out"; fi
done
# Only what this app uses: the Cosmoe libraries the binary links (libtracker,
# libbnetapi, libopengl...), the image translators haiku-app.env names
# (APPIMAGE_TRANSLATORS; unset = all of them), and the catalogs of exactly those
# libraries and translators.
LIBS="libbe.so libcosmoe-x11.so libcosmoe-wayland.so"
CATALOGS="x-vnd.Haiku-libbe x-vnd.Haiku-libtextencoding"
for lib in $(readelf -d "$APP_NAME" | sed -n 's/.*NEEDED.*\[\(lib[^]]*\)\]/\1/p'); do
	case " $LIBS " in *" $lib "*) continue ;; esac
	[ -e "$CROOT/lib/$lib" ] || continue	# not Cosmoe's: linuxdeploy bundles it
	LIBS="$LIBS $lib"
	[ "$lib" != libtracker.so ] || CATALOGS="$CATALOGS x-vnd.Haiku-libtracker"
done
for lib in $LIBS; do
	# under the name the binary asks for (e.g. libbnetapi.so.0), not a symlink
	install -m 0755 "$(readlink -f "$CROOT/lib/$lib")" "$APPDIR/usr/lib/$lib"
done
# TrayExport: Deskbar items (replicants) in the desktop's own tray when
# Hokku's Deskbar isn't running. BDeskbar starts it from beside libbe.
EXTRA_EXECUTABLES=""
if [ -x "$CROOT/bin/TrayExport" ]; then
	install -m 0755 "$CROOT/bin/TrayExport" "$APPDIR/usr/bin/TrayExport"
	EXTRA_EXECUTABLES="--executable $APPDIR/usr/bin/TrayExport"
fi
mkdir -p "$APPDIR/usr/lib/addons/Translators"
cp -a "$CROOT/lib/addons/control_look" "$APPDIR/usr/lib/addons/"
if [ -z "${APPIMAGE_TRANSLATORS+set}" ]; then
	APPIMAGE_TRANSLATORS=$(cd "$CROOT/lib/addons/Translators" && ls *Translator.so | sed 's/Translator\.so$//')
fi
for t in $APPIMAGE_TRANSLATORS; do
	[ -f "$CROOT/lib/addons/Translators/${t}Translator.so" ] \
		|| { echo "build-appimage: no ${t}Translator.so in Cosmoe" >&2; exit 1; }
	cp "$CROOT/lib/addons/Translators/${t}Translator.so" "$APPDIR/usr/lib/addons/Translators/"
	CATALOGS="$CATALOGS x-vnd.Haiku-${t}Translator"
done
for d in mime_db artwork; do
	cp -a "$CROOT/share/cosmoe/$d" "$APPDIR/usr/share/cosmoe/"
done
CATDIR="$APPDIR/usr/share/cosmoe/locale/catalogs"
mkdir -p "$CATDIR"
for c in $CATALOGS; do
	[ ! -d "$CROOT/share/cosmoe/locale/catalogs/$c" ] || cp -a "$CROOT/share/cosmoe/locale/catalogs/$c" "$CATDIR/"
done
cp -a "$CROOT"/share/cosmoe/*.png "$APPDIR/usr/share/cosmoe/" 2>/dev/null || :
for f in NotoSans-Regular NotoSans-Bold NotoSans-Italic NotoSans-BoldItalic \
		NotoSansMono-Regular NotoSansMono-Bold; do
	find "$CROOT/share/fonts" -name "$f.ttf" -exec cp {} "$APPDIR/usr/share/fonts/noto/" \;
done
# Fonts the app asks for by name (haiku-app.env APPIMAGE_FONTS_EXTRA), from Cosmoe's fonts or
# the build host's (e.g. Ubuntu's fonts-noto-core via APPIMAGE_APT_EXTRA). Missing = error.
for f in ${APPIMAGE_FONTS_EXTRA:-}; do
	src=$(find "$CROOT/share/fonts" /usr/share/fonts -name "$f.ttf" 2>/dev/null | head -1)
	[ -n "$src" ] || { echo "build-appimage: font $f.ttf not found" >&2; exit 1; }
	cp "$src" "$APPDIR/usr/share/fonts/noto/"
done
cp packaging/appimage/fonts.conf "$APPDIR/etc/fonts/fonts.conf"
cp "$([ -f LICENSE ] && echo LICENSE || echo COPYING)" "$DOC/LICENSE"
cp "$WORK/src/License.md" "$DOC/COSMOE-LICENSE.md" 2>/dev/null \
	|| curl -fsSL "https://raw.githubusercontent.com/$COSMOE_REPO/$COSMOE_TAG/License.md" \
		-o "$DOC/COSMOE-LICENSE.md"
find "$APPDIR/usr/lib" -name '*.so' -exec strip --strip-unneeded {} \;

# desktop entry, icon and AppRun from haiku-app.env
GEN="$ROOT/obj/appimage-gen"
rm -rf "$GEN" && mkdir -p "$GEN"
# Hokku derives both launcher identities from the app signature. The desktop
# file ID must match the Wayland app_id; StartupWMClass must match X11's
# WM_CLASS. Otherwise docks and application menus show a generic icon and do
# not associate the running window with the launcher.
APP_ID=${APP_ID:-$APP_CMD}
WM_CLASS=${WM_CLASS:-$APP_NAME}
DESKTOP_FILE="$GEN/$APP_ID.desktop"
cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=$APP_NAME
Comment=$SUMMARY
Exec=$APP_NAME %F
Icon=$APP_CMD
Terminal=false
Categories=$DESKTOP_CATEGORIES
StartupWMClass=$WM_CLASS
EOF
cp packaging/appimage/icon.png "$GEN/$APP_CMD.png"
# Install the icon ourselves as well as passing it to linuxdeploy: the latter
# places it under hicolor, but an explicit copy keeps the launcher icon if that
# step changes. Desktops scale the 256x256 original down for smaller panels.
ICON_DIR="$APPDIR/usr/share/icons/hicolor/256x256/apps"
mkdir -p "$ICON_DIR"
cp packaging/appimage/icon.png "$ICON_DIR/$APP_CMD.png"
sed "s|@APP_NAME@|$APP_NAME|g" packaging/appimage/AppRun.in > "$GEN/AppRun"
chmod +x "$GEN/AppRun"

# 4. Bundle the libraries Cosmoe and the app need (ICU, pango, cairo, image
#    codecs, the app's own -l libraries), leaving out the ones every desktop
#    has (glibc, X11, fontconfig, GL...). NO_STRIP: linuxdeploy's strip is
#    older than some distros' libraries.
fetch() {
	[ -x "$WORK/tools/$1" ] || { curl -fsSL "$2" -o "$WORK/tools/$1"; chmod +x "$WORK/tools/$1"; }
}
fetch linuxdeploy "https://github.com/linuxdeploy/linuxdeploy/releases/download/$LINUXDEPLOY_TAG/linuxdeploy-$ARCH.AppImage"
fetch appimagetool "https://github.com/AppImage/appimagetool/releases/download/$APPIMAGETOOL_TAG/appimagetool-$ARCH.AppImage"
export APPIMAGE_EXTRACT_AND_RUN=1	# no FUSE needed (CI containers)

# The bundled AppImage runtimes can fail to mount/extract their own payload in
# containers. Compute the squashfs offset from the ELF section table and use
# unsquashfs directly; this also works without FUSE.
command -v unsquashfs >/dev/null \
	|| { echo "build-appimage: unsquashfs (squashfs-tools) is required" >&2; exit 1; }
extract_appimage() {
	src=$1 dest=$2
	[ -x "$dest/AppRun" ] && return 0
	OFFSET=$(readelf -h "$src" | awk '
		/Start of section headers:/ { shoff = $5 }
		/Size of section headers:/ { shentsize = $5 }
		/Number of section headers:/ { shnum = $5 }
		END { print shoff + shentsize * shnum }')
	[ -n "$OFFSET" ] && [ "$OFFSET" -gt 0 ] \
		|| { echo "build-appimage: no AppImage offset in $src" >&2; exit 1; }
	rm -rf "$dest"
	unsquashfs -o "$OFFSET" -d "$dest" "$src" >/dev/null
	chmod +x "$dest/AppRun"
}

# linuxdeploy appends $ORIGIN to a RUNPATH but keeps what is there, and
# Cosmoe bakes in /usr/lib, which would make the AppImage prefer the host's
# ICU, pango and cairo. Reset them first with linuxdeploy's own patchelf.
LDROOT="$WORK/tools/linuxdeploy-root"
extract_appimage "$WORK/tools/linuxdeploy" "$LDROOT"
PATCHELF=$(find "$LDROOT" -name patchelf -type f | head -1)
for so in "$APPDIR"/usr/lib/*.so "$APPDIR"/usr/lib/*.so.*; do
	[ ! -e "$so" ] || "$PATCHELF" --set-rpath '$ORIGIN' "$so"
done
for so in $(find "$APPDIR/usr/lib/addons" -name '*.so'); do
	"$PATCHELF" --set-rpath '$ORIGIN/../..' "$so"
done
[ ! -e "$APPDIR/usr/bin/TrayExport" ] \
	|| "$PATCHELF" --set-rpath '$ORIGIN/../lib' "$APPDIR/usr/bin/TrayExport"
DEPS_ONLY=""
for so in $(find "$APPDIR/usr/lib/addons" -name '*.so') \
		"$APPDIR/usr/lib/libcosmoe-x11.so" "$APPDIR/usr/lib/libcosmoe-wayland.so"; do
	DEPS_ONLY="$DEPS_ONLY --deploy-deps-only=$so"
done
# shellcheck disable=SC2086
NO_STRIP=1 LD_LIBRARY_PATH="$APPDIR/usr/lib" "$LDROOT/AppRun" --appdir "$APPDIR" \
	--executable "$APPDIR/usr/bin/$APP_NAME" $EXTRA_EXECUTABLES $DEPS_ONLY \
	--desktop-file "$DESKTOP_FILE" \
	--icon-file "$GEN/$APP_CMD.png" \
	--custom-apprun "$GEN/AppRun"

# The launcher needs both the icon at the XDG path and the WM_CLASS that Hokku
# puts on the window; otherwise docks and application menus show a generic
# icon and do not associate the running window with the launcher.
[ -s "$ICON_DIR/$APP_CMD.png" ] || { echo "build-appimage: launcher icon missing" >&2; exit 1; }
grep -qx "StartupWMClass=$WM_CLASS" "$DESKTOP_FILE" \
	|| { echo "build-appimage: desktop StartupWMClass is not $WM_CLASS" >&2; exit 1; }
grep -qx "Icon=$APP_CMD" "$DESKTOP_FILE" \
	|| { echo "build-appimage: desktop Icon is not $APP_CMD" >&2; exit 1; }

# 5. Pack
ATROOT="$WORK/tools/appimagetool-root"
extract_appimage "$WORK/tools/appimagetool" "$ATROOT"
rm -f "$OUT"
ARCH=$ARCH "$ATROOT/AppRun" --no-appstream "$APPDIR" "$OUT"
echo "Built $OUT"
