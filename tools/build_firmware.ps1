# Builds The Black Cat firmware for the ESP32-S3-Touch-AMOLED-2.06 (the board does not need to be connected).
# Usage:  powershell -ExecutionPolicy Bypass -File tools\build_firmware.ps1
#
# What it does:
#  1. copies app/ into firmware/gad/src/app (Arduino builds only what is in the sketch folder)
#  2. generates lv_conf.h from the installed LVGL template + firmware/lv_conf.defaults
#  3. builds with arduino-cli and the same settings as the Waveshare examples

# With -Device d1 (or d2, d3): for the cable install, writes name and password into the device
# (from firmware/secrets.h). Without: the same program for everyone with no passwords, for Wi-Fi updates.
param([string]$Device = "")
$ErrorActionPreference = "Stop"
$root   = Resolve-Path (Join-Path $PSScriptRoot "..")
$sketch = Join-Path $root "firmware\gad"
$build  = Join-Path $root "firmware\build"
$cli    = "$env:LOCALAPPDATA\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
if (-not (Test-Path $cli)) { $cli = "arduino-cli" }

# 1. Codice dell'app
$dst = Join-Path $sketch "src\app"
if (Test-Path $dst) { Remove-Item $dst -Recurse -Force }
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item (Join-Path $root "app\*") $dst -Recurse -Force

# 1b. Name and password (the file is always there: if it appeared or disappeared everything would rebuild)
$secOut = Join-Path $sketch "secrets.h"
if ($Device) {
    if ($Device -notmatch '^d[123]$') { throw "Invalid device" }
    $sec = [IO.File]::ReadAllText((Join-Path $root "firmware\secrets.h"))
    $sec = [regex]::Replace($sec, '(#define GAD_DEVICE_ID\s+)"d\d"', "`$1`"$Device`"")
    [IO.File]::WriteAllText($secOut, $sec)
} else {
    [IO.File]::WriteAllText($secOut, "#pragma once`n#define GAD_RELEASE 1`n")
}

# 2. lv_conf.h
$user = (& $cli config get directories.user 2>$null | Out-String).Trim()
if (-not $user) { $user = Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Arduino" }
$libs = Join-Path $user "libraries"
Write-Host "Arduino libraries: $libs"
$template = Join-Path $libs "lvgl\lv_conf_template.h"
$conf = [IO.File]::ReadAllText($template)
$conf = $conf -replace '#if 0 /\* Set this to "1" to enable content \*/', '#if 1'
$conf = $conf -replace '#if 0 /\*Set it to "1" to enable content\*/', '#if 1'
foreach ($line in Get-Content (Join-Path $root "firmware\lv_conf.defaults")) {
    if ($line -match '^\s*(LV_\w+)\s+(.+?)\s*$') {
        $key = $Matches[1]; $val = $Matches[2]
        $conf = [regex]::Replace($conf, "(?m)^(\s*#define\s+$key)\s+.*$", "`$1 $val")
    }
}
$confDir = Join-Path $build "conf"
New-Item -ItemType Directory -Force $confDir | Out-Null
# We write lv_conf.h only if it changed: if we update its date for no reason,
# Arduino rebuilds the whole of LVGL from scratch (hundreds of files, many minutes)
function Write-IfChanged($path, $text) {
    if ((Test-Path $path) -and ([IO.File]::ReadAllText($path) -eq $text)) { return }
    [IO.File]::WriteAllText($path, $text)
}
Write-IfChanged (Join-Path $confDir "lv_conf.h") $conf
# The LVGL library, when Arduino builds it, looks for lv_conf.h next to its folder
# (libraries\lv_conf.h): it is the standard LVGL setup on Arduino
Write-IfChanged (Join-Path $libs "lv_conf.h") $conf

# 3. Build
$fqbn  = "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc"
# Header index: without it, each file takes 5 times as long (see tools/fast_headers.py)
$pkg  = "$env:LOCALAPPDATA\Arduino15\packages\esp32"
$core = (Get-ChildItem "$pkg\hardware\esp32" | Select-Object -Last 1).FullName
$sdk  = (Get-ChildItem "$pkg\tools\esp32s3-libs" | Select-Object -Last 1).FullName
$gxx  = (Get-ChildItem "$pkg\tools\esp-x32\*\bin\xtensa-esp32s3-elf-g++.exe" | Select-Object -Last 1).FullName
$fast = Join-Path $build "fast"
& python (Join-Path $PSScriptRoot "fast_headers.py") $sdk "$core\cores\esp32" "$core\variants\esp32s3" $gxx $fast
if ($LASTEXITCODE -ne 0) { throw "Header index failed" }
$base   = "-DLV_CONF_INCLUDE_SIMPLE -I`"$confDir`" -I`"$dst`""
$cflags = "$base -I`"$fast`""
$flags  = "$base -I`"${fast}_cpp`" -I`"$fast`""
& $cli compile --jobs 8 --fqbn $fqbn --build-path (Join-Path $build "out") `
    --build-property "compiler.c.extra_flags=$cflags" `
    --build-property "compiler.cpp.extra_flags=$flags" `
    $sketch
exit $LASTEXITCODE
