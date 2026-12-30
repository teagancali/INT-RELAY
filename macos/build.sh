#!/bin/bash
# Builds INT RELAY.app with nothing but Apple's command line tools.
#   macos/build.sh           one app for Apple silicon and Intel
#   macos/build.sh --fast    only this Mac's own processor, for trying a change
#   macos/build.sh --test    build, then run the tests
#   macos/build.sh --zip     build, then make the ZIP for a release
set -euo pipefail
cd "$(dirname "$0")/.."
fast=false;tests=false;zip=false
for option in "$@"; do case $option in
    --fast) fast=true;; --test) tests=true;; --zip) zip=true;;
    *) echo "Unknown option $option" >&2; exit 2;;
esac; done
export MACOSX_DEPLOYMENT_TARGET=13.0
export SDK="$(xcrun --show-sdk-path)"
# An old, nearly empty copy of the C++ headers in the tools folder can hide
# the real ones. Always name the ones that belong to the SDK.
export CPLUS_INCLUDE_PATH="$SDK/usr/include/c++/v1"
archs=(arm64 x86_64)
if $fast; then archs=("$(uname -m)"); fi
export ARCH_FLAGS="" OBJ=build/mac/obj
for arch in "${archs[@]}"; do ARCH_FLAGS+=" -arch $arch"; done
$fast && OBJ=build/mac/obj-fast
version=$(sed -n 's/^#define APP_VERSION.*"\([0-9.]*\)".*/\1/p' src/version.h)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "No version in src/version.h" >&2; exit 1; }
name="INT RELAY"
app="build/mac/$name.app"
resources="$app/Contents/Resources"
mkdir -p "$resources" "$app/Contents/MacOS" "$OBJ"
plutil -lint -s macos/Info.plist
cp macos/Info.plist "$app/Contents/"
plutil -replace CFBundleShortVersionString -string "$version" "$app/Contents/Info.plist"
plutil -replace CFBundleVersion -string "$version" "$app/Contents/Info.plist"
rsync -a --delete Skins "$resources/"
# The same icon as on Windows.
if [[ ! -f "$resources/$name.icns" || src/hud.ico -nt "$resources/$name.icns" ]]; then
    set=build/mac/icon.iconset; mkdir -p "$set"
    for size in 16 32 128 256 512; do
        sips -s format png -z "$size" "$size" src/hud.ico --out "$set/icon_${size}x${size}.png" >/dev/null
        sips -s format png -z "$((size*2))" "$((size*2))" src/hud.ico --out "$set/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$set" -o "$resources/$name.icns"
fi
cp third_party/maps/*.bin third_party/energy/plants.bin third_party/stations/catalog.bin "$resources/"
cp LICENSE "$resources/"
cp third_party/sgp4/LICENSE "$resources/SGP4.txt"
cp third_party/astronomy/LICENSE "$resources/Astronomy.txt"
cp third_party/sky/LICENSE "$resources/Sky.txt"
cp third_party/picojson-LICENSE.txt third_party/maps/SeaRoute-LICENSE.txt third_party/maps/Parks-LICENSE.txt "$resources/"

# The updater, the installed screen saver and the hardware readings are
# separate programs on Windows. macos/ has its own versions of those.
sources=(third_party/astronomy/astronomy.c
    macos/{app,tests,platform,metrics,media,text,win32-gdi,win32-user}.mm
    src/{aircraft,cooling,cruises,data,desktop,dsn,energy,ephemeris,feeds,full-map,instruments,juno,language,launch,layout,main,map,map-search,map-window,marine,receivers,render,restrictions,satellites,screensaver,settings,stations,wire}.cpp)
compile() {
    local source=$1 out="$OBJ/$(basename "$1").o"
    # Skip a file when nothing it reads has changed since the last build.
    if [[ -f $out && -f $out.d ]]; then
        local fresh=true file
        while IFS= read -r file; do
            if [[ ! -e $file || $file -nt $out ]]; then fresh=false; break; fi
        done < <(sed -e 's/^[^:]*://' -e 's/ *\\$//' "$out.d" | tr ' ' '\n' | grep -v '^$')
        $fresh && [[ $out -nt macos/build.sh ]] && return 0
    fi
    if [[ $source = *.c ]]; then clang $ARCH_FLAGS -O2 -std=c11 -MMD -MF "$out.d" -c "$source" -o "$out"; return; fi
    local flags=(-O2 -std=c++20 -isysroot "$SDK" -isystem "$SDK/usr/include/libxml2" -Imacos/shim -Imacos -Isrc -isystem third_party
        -Wall -Wno-deprecated-declarations -Wno-c++11-narrowing -Wno-deprecated-enum-enum-conversion -Wno-deprecated-anon-enum-enum-conversion)
    if [[ $source = *.mm ]]; then flags+=(-fobjc-arc); fi
    clang++ $ARCH_FLAGS "${flags[@]}" -MMD -MF "$out.d" -c "$source" -o "$out" || { rm -f "$out"; return 1; }
}
export -f compile
printf '%s\n' "${sources[@]}" | xargs -P "$(sysctl -n hw.perflevel0.physicalcpu 2>/dev/null || echo 4)" -n 1 /bin/bash -c 'compile "$1"' _
objects=()
for file in "${sources[@]}"; do objects+=("$OBJ/$(basename "$file").o"); done
exe="$app/Contents/MacOS/$name"
clang++ $ARCH_FLAGS -isysroot "$SDK" -Wl,-dead_strip "${objects[@]}" -o "$exe" -framework NaturalLanguage -framework Cocoa -framework QuartzCore \
    -framework IOSurface -framework ServiceManagement -framework CoreText -framework IOKit -framework ImageIO -framework CoreAudio -lcurl -lxml2
for arch in "${archs[@]}"; do lipo "$exe" -verify_arch "$arch"; done
codesign --force --sign - "$app" 2>/dev/null
codesign --verify --strict --all-architectures "$app"
echo "Built $app, version $version, for ${archs[*]}"
if $tests; then "$exe" --test; fi
if $zip; then
    $fast && { echo "A release needs both processors. Leave out --fast." >&2; exit 1; }
    rm -f "build/mac/INT-RELAY-$version-mac.zip"
    ditto -c -k --norsrc --keepParent "$app" "build/mac/INT-RELAY-$version-mac.zip"
    (cd build/mac && shasum -a 256 "INT-RELAY-$version-mac.zip" | tee "INT-RELAY-$version-mac.zip.sha256")
fi
