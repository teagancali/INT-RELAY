[CmdletBinding()]
param([switch]$Test, [switch]$TestWeather, [switch]$Package)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    foreach ($tool in 'g++','gcc','windres','objdump') {
        if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
            throw "Missing $tool. Add the bin directory of a 64-bit MinGW-w64 POSIX toolchain to PATH."
        }
    }
    if ((& g++ -dumpmachine) -notmatch '^x86_64-w64-mingw32') { throw 'An x64 MinGW-w64 compiler is required.' }
    foreach ($dir in 'build','dist') { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    $flags = @('-std=c++17','-Os','-Wall','-Wextra','-DUNICODE','-D_UNICODE',
               '-Isrc','-isystem','src/third_party','-finput-charset=UTF-8','-fexec-charset=UTF-8',
               '-ffunction-sections','-fdata-sections')
    $libs = @('-static','-Wl,--gc-sections','-lgdiplus','-liphlpapi','-lwinhttp','-lpdh','-lcomctl32','-lcomdlg32',
              '-lshcore','-ldwmapi','-luxtheme','-lgdi32','-lshell32','-lole32','-luuid','-lws2_32','-lruntimeobject','-loleaut32','-lwbemuuid','-lcabinet','-lwinmm','-lsetupapi','-lpowrprof','-lshlwapi','-lxmllite','-ldxgi','-lversion','-lbcrypt')
    $common = @('build/updater.o','build/odds-widget.o','build/assist.o','build/watch.o','build/breaking.o','build/alert-card.o','build/ai.o','build/layers.o','build/wire.o','build/map-window.o','build/map-search.o','build/windows-saver.o','build/full-map.o','build/screensaver.o','build/instruments.o','build/energy.o','build/restrictions.o','build/cruises.o','build/ephemeris.o','build/feeds.o','build/dsn.o','build/juno.o','build/receivers.o','build/stations.o','build/telemetry.o','build/astronomy.o','build/layout.o','build/metrics.o','build/cooling.o','build/media.o','build/render.o','build/map.o','build/data.o','build/launch.o','build/aircraft.o','build/marine.o','build/satellites.o','build/language.o','build/startup.o','build/system.o')
    & windres -I . src/hud.rc -O coff -o build/resources.o
    if ($LASTEXITCODE) { throw 'Windows resources failed to compile.' }
    & gcc -std=c11 -Os -ffunction-sections -fdata-sections -c src/third_party/astronomy/astronomy.c -o build/astronomy.o
    if ($LASTEXITCODE) { throw 'Astronomy Engine compilation failed.' }
    foreach ($file in 'updater','odds-widget','assist','watch','breaking','alert-card','ai','layers','windows-saver','wire','full-map','screensaver','instruments','energy','ephemeris','feeds','restrictions','cruises','dsn','juno','receivers','stations','telemetry','layout','metrics','cooling','media','render','map','data','launch','aircraft','marine','satellites','language','startup','system','settings','desktop','main','map-window','map-search') {
        Write-Host "Compiling $file.cpp"
        $options = $flags
        # Optimize the full-screen projection and bloom loops for throughput.
        if ($file -in 'screensaver','full-map','map-window') { $options += '-O2' }
        # GCC 12 warns on the inactive union in picojson's null value.
        if ($file -in 'data','feeds','telemetry','energy','restrictions','updater','layers','ai','watch') { $options += '-Wno-maybe-uninitialized' }
        & g++ @options -c "src/$file.cpp" -o "build/$file.o"
        if ($LASTEXITCODE) { throw "Compilation failed for $file." }
    }
    & g++ -s -mwindows -municode -o build/norad-at-home.exe @common build/settings.o build/desktop.o build/main.o build/resources.o @libs
    if ($LASTEXITCODE) { throw 'Link failed.' }
    $imports = & objdump -p build/norad-at-home.exe
    if ($LASTEXITCODE -or ($imports -match 'DLL Name: lib(gcc|stdc|winpthread)')) { throw 'Static runtime check failed.' }
    if ($Test -or $TestWeather) {
        & g++ @flags src/tests/test.cpp -o build/tests.exe build/settings.o build/resources.o @common @libs
        if ($LASTEXITCODE) { throw 'Test compilation failed.' }
        if ($TestWeather) { & .\build\tests.exe --weather } else { & .\build\tests.exe }
        if ($LASTEXITCODE) { throw 'HUD tests failed.' }
        & g++ @flags -Wno-maybe-uninitialized src/tests/updater.cpp build/language.o build/resources.o -o build/test-updater.exe @libs
        if ($LASTEXITCODE) { throw 'Updater test compilation failed.' }
        & .\build\test-updater.exe
        if ($LASTEXITCODE) { throw 'Updater tests failed.' }
        & g++ @flags src/tests/desktop.cpp build/desktop.o -static -o build/desktop-test.exe
        if ($LASTEXITCODE) { throw 'Desktop test compilation failed.' }
    }
    Copy-Item -LiteralPath build/norad-at-home.exe -Destination "dist/INTMON.exe" -Force
    Copy-Item -LiteralPath build/norad-at-home.exe -Destination "build/INTMON.scr" -Force
    Get-Item -LiteralPath "dist/INTMON.exe" | Select-Object FullName,Length
    if ($Package) {
        $version = [regex]::Match((Get-Content -Raw src/version.h), 'APP_VERSION "([^"]+)"').Groups[1].Value
        $licenses = @{ Parks='maps/Parks-LICENSE.txt'; SeaRoute='maps/SeaRoute-LICENSE.txt'; astronomy='astronomy/LICENSE'
                       picojson='picojson-LICENSE.txt'; sgp4='sgp4/LICENSE'; sky='sky/LICENSE' }
        # Two ZIPs of the same program. Copies up to 0.8.0 update only from
        # INT-RELAY-<version>.zip holding "INT RELAY.exe". Attach both to every release.
        foreach ($kind in @(@{ Zip='INTMON'; Name='INTMON' }, @{ Zip='INT-RELAY'; Name='INT RELAY' })) {
            $folder = "build/package/$($kind.Zip)/INTMON $version"
            if (Test-Path -LiteralPath $folder) { Remove-Item -LiteralPath $folder -Recurse -Force }
            New-Item -ItemType Directory -Force -Path "$folder/licenses" | Out-Null
            foreach ($extension in 'exe','scr') { Copy-Item -LiteralPath "dist/INTMON.exe" -Destination "$folder/$($kind.Name).$extension" }
            Copy-Item -LiteralPath src/Skins -Destination $folder -Recurse
            Copy-Item -LiteralPath LICENSE,docs/CHANGELOG.md -Destination $folder
            foreach ($name in $licenses.Keys) { Copy-Item -LiteralPath "src/third_party/$($licenses[$name])" -Destination "$folder/licenses/$name.txt" }
            $zip = "dist/$($kind.Zip)-$version.zip"
            Compress-Archive -LiteralPath $folder -DestinationPath $zip -Force
            Get-Item -LiteralPath $zip | Select-Object FullName,Length
        }
    }
} finally {
    Pop-Location
}
