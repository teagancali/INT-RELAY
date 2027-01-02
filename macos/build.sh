#!/bin/bash
# Builds INTMON.app with nothing but Apple's command line tools.
# For Macs with Apple silicon.
#   macos/build.sh           build the app
#   macos/build.sh --test    build, then run the tests
#   macos/build.sh --zip     build, then make the ZIP for a release
set -euo pipefail
cd "$(dirname "$0")/.."
tests=false;zip=false
for option in "$@"; do case $option in
    --test) tests=true;; --zip) zip=true;;
    *) echo "Unknown option $option" >&2; exit 2;;
esac; done
export MACOSX_DEPLOYMENT_TARGET=13.0
export SDK="$(xcrun --show-sdk-path)"
# An old, nearly empty copy of the C++ headers in the tools folder can hide
# the real ones. Always name the ones that belong to the SDK.
export CPLUS_INCLUDE_PATH="$SDK/usr/include/c++/v1"
archs=(arm64)
export ARCH_FLAGS="" OBJ=build/mac/obj
for arch in "${archs[@]}"; do ARCH_FLAGS+=" -arch $arch"; done
version=$(sed -n 's/^#define APP_VERSION.*"\([0-9.]*\)".*/\1/p' src/version.h)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "No version in src/version.h" >&2; exit 1; }
name="INTMON"
app="build/mac/$name.app"
resources="$app/Contents/Resources"
mkdir -p "$resources" "$app/Contents/MacOS" "$OBJ"
plutil -lint -s macos/Info.plist
cp macos/Info.plist "$app/Contents/"
plutil -replace CFBundleShortVersionString -string "$version" "$app/Contents/Info.plist"
plutil -replace CFBundleVersion -string "$version" "$app/Contents/Info.plist"
rsync -a --delete src/Skins "$resources/"
# The same icon as on Windows.
if [[ ! -f "$resources/$name.icns" || src/hud.ico -nt "$resources/$name.icns" ]]; then
    set=build/mac/icon.iconset; mkdir -p "$set"
    for size in 16 32 128 256 512; do
        sips -s format png -z "$size" "$size" src/hud.ico --out "$set/icon_${size}x${size}.png" >/dev/null
        sips -s format png -z "$((size*2))" "$((size*2))" src/hud.ico --out "$set/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$set" -o "$resources/$name.icns"
fi
cp src/third_party/maps/*.bin src/third_party/energy/plants.bin src/third_party/stations/catalog.bin "$resources/"
cp LICENSE "$resources/"
cp src/alert-amber.png src/alert-red.png "$resources/"
cp src/third_party/sgp4/LICENSE "$resources/SGP4.txt"
cp src/third_party/astronomy/LICENSE "$resources/Astronomy.txt"
cp src/third_party/sky/LICENSE "$resources/Sky.txt"
cp src/third_party/picojson-LICENSE.txt src/third_party/maps/SeaRoute-LICENSE.txt src/third_party/maps/Parks-LICENSE.txt "$resources/"

# The updater, the installed screen saver and the hardware readings work
# differently on Windows. macos/ has its own versions of those.
sources=(src/third_party/astronomy/astronomy.c
    macos/{app,platform,metrics,media,text,win32-gdi,win32-user,updater}.mm
    src/{ai,aircraft,assist,cooling,cruises,data,desktop,dsn,energy,ephemeris,feeds,full-map,instruments,juno,language,launch,layers,layout,main,map,map-search,map-window,marine,odds-widget,receivers,render,restrictions,satellites,screensaver,settings,stations,watch,breaking,alert-card,wire}.cpp)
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
    local flags=(-O2 -std=c++20 -isysroot "$SDK" -isystem "$SDK/usr/include/libxml2" -Imacos/shim -Imacos -Isrc -isystem src/third_party
        -Wall -Wno-deprecated-declarations -Wno-c++11-narrowing -Wno-deprecated-enum-enum-conversion -Wno-deprecated-anon-enum-enum-conversion)
    if [[ $source = *.mm ]]; then flags+=(-fobjc-arc); fi
    if [[ $source = src/tests/* ]]; then flags+=(-O1 -Dmain=sharedTests -include macos/test-support.hpp); fi
    clang++ $ARCH_FLAGS "${flags[@]}" -MMD -MF "$out.d" -c "$source" -o "$out" || { rm -f "$out"; return 1; }
}
export -f compile
printf '%s\n' "${sources[@]}" | xargs -P "$(sysctl -n hw.perflevel0.physicalcpu 2>/dev/null || echo 4)" -n 1 /bin/bash -c 'compile "$1"' _
objects=()
for file in "${sources[@]}"; do objects+=("$OBJ/$(basename "$file").o"); done
exe="$app/Contents/MacOS/$name"
frameworks=(-framework UserNotifications -framework NaturalLanguage -framework Cocoa -framework Security -framework QuartzCore \
    -framework IOSurface -framework ServiceManagement -framework CoreText -framework IOKit -framework ImageIO -framework CoreAudio -lcurl -lxml2)
clang++ $ARCH_FLAGS -isysroot "$SDK" -Wl,-dead_strip "${objects[@]}" -o "$exe" "${frameworks[@]}"
for arch in "${archs[@]}"; do lipo "$exe" -verify_arch "$arch"; done
codesign --force --sign - "$app" 2>/dev/null
codesign --verify --strict --all-architectures "$app"
echo "Built $app, version $version, for ${archs[*]}"
if $tests; then
    # The same program with the tests linked in, in its own folder with its own settings.
    copy=build/mac/tests; folder=$(mktemp -d)
    mkdir -p "$copy/Contents/MacOS"
    ln -sfn "../../$name.app/Contents/Resources" "$copy/Contents/Resources"
    cp "$app/Contents/Info.plist" "$copy/Contents/"
    printf '%s\n' src/tests/test.cpp macos/tests.mm | xargs -P 2 -n 1 /bin/bash -c 'compile "$1"' _
    clang++ $ARCH_FLAGS -isysroot "$SDK" "${objects[@]}" "$OBJ/test.cpp.o" "$OBJ/tests.mm.o" -o "$copy/Contents/MacOS/tests" "${frameworks[@]}"
    result=0; "$copy/Contents/MacOS/tests" --data "$folder" --test || result=$?
    rm -rf "$folder"
    [[ $result = 0 ]] || { echo "The tests failed." >&2; exit 1; }
fi
if $zip; then
    pack() { # app, ZIP
        rm -f "build/mac/$2"
        ditto -c -k --norsrc --keepParent "$1" "build/mac/$2"
        (cd build/mac && shasum -a 256 "$2" | tee "$2.sha256")
    }
    pack "$app" "INTMON-$version-mac.zip"
    # Copies up to 0.8.0 update only from this ZIP name, holding an app of the
    # old name. Same program. Attach both ZIPs to every release.
    legacy=build/mac/legacy; rm -rf "$legacy"; mkdir -p "$legacy"
    ditto "$app" "$legacy/INT RELAY.app"
    codesign --verify --strict --all-architectures "$legacy/INT RELAY.app"
    [[ $(plutil -extract CFBundleIdentifier raw "$legacy/INT RELAY.app/Contents/Info.plist") = io.github.teagancali.int-relay ]]
    pack "$legacy/INT RELAY.app" "INT-RELAY-$version-mac.zip"
fi
