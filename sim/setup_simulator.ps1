# setup_simulator.ps1
# Prepares the LVGL simulator for The Black Cat. Can be run again safely.
#  1. clones lv_port_pc_visual_studio into .\simulator (if missing)
#  2. connects our code (sim\gad_app.props) to the Visual Studio project
#  3. enables the fonts we need in lv_conf.defaults
# Usage, from the project folder:  powershell -ExecutionPolicy Bypass -File sim\setup_simulator.ps1

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sim  = Join-Path $root 'simulator'

if (-not (Test-Path $sim)) {
    git clone --recurse-submodules --depth 1 --shallow-submodules `
        https://github.com/lvgl/lv_port_pc_visual_studio.git $sim
}

# Same LVGL version as the Waveshare examples for the 2.06 (v9.3.0),
# so code tested in the simulator builds the same on the device.
$lvglVersion = 'v9.3.0'
$lvgl = Join-Path $sim 'LvglPlatform\lvgl'
$tag = git -C $lvgl describe --tags --exact-match 2>$null
if ($tag -ne $lvglVersion) {
    git -C $lvgl fetch --depth 1 origin tag $lvglVersion
    git -C $lvgl checkout -q $lvglVersion
    Write-Host "LVGL portato a $lvglVersion"
}

$proj   = Join-Path $sim 'LvglWindowsSimulator\LvglWindowsSimulator.vcxproj'
$import = '  <Import Project="..\..\sim\gad_app.props" />'
$text   = [IO.File]::ReadAllText($proj)
if ($text -notmatch [regex]::Escape('sim\gad_app.props')) {
    $text = $text -replace '</Project>\s*$', "$import`r`n</Project>`r`n"
    [IO.File]::WriteAllText($proj, $text, (New-Object Text.UTF8Encoding $true))
    Write-Host 'Progetto collegato a sim\gad_app.props'
}

$defaults = Join-Path $sim 'LvglWindowsSimulator\lv_conf.defaults'
$wanted = @('LV_FONT_MONTSERRAT_48 1')
$current = Get-Content $defaults
foreach ($line in $wanted) {
    if ($current -notcontains $line) {
        Add-Content -Path $defaults -Value $line
        Write-Host "Aggiunto a lv_conf.defaults: $line"
    }
}

# Generates lv_conf.h from the template of the LVGL version in use + lv_conf.defaults.
# This way the simulator uses the same options whatever version is chosen.
$template = Join-Path $sim 'LvglPlatform\lvgl\lv_conf_template.h'
$conf = [IO.File]::ReadAllText($template)
$conf = $conf -replace '#if 0 /\* Set this to "1" to enable content \*/', '#if 1'
$conf = $conf -replace '#if 0 /\*Set it to "1" to enable content\*/', '#if 1'
foreach ($line in Get-Content $defaults) {
    if ($line -match '^\s*(LV_\w+)\s+(.+?)\s*$') {
        $key = $Matches[1]; $val = $Matches[2]
        $conf = [regex]::Replace($conf, "(?m)^(\s*#define\s+$key)\s+.*$", "`$1 $val")
    }
}
# Same file also for the LvglWindows library: the VS project "migration" sometimes
# makes it read its own lv_conf.h (written for another LVGL version) and the build breaks.
foreach ($dir in 'LvglWindowsSimulator', 'LvglWindows') {
    [IO.File]::WriteAllText((Join-Path $sim "$dir\lv_conf.h"), $conf)
}
Write-Host 'Generato lv_conf.h'

Write-Host 'Simulatore pronto. Apri simulator\LVGL.slnx, progetto LvglWindowsSimulator, x64.'
