# Copies the web page into the public web repository (only the web folder, no firmware).
# Usage:  powershell -ExecutionPolicy Bypass -File tools\publish_web.ps1
# Then in GitHub Desktop: repository "gad-web", Commit and Push.

$ErrorActionPreference = "Stop"
$src = Join-Path $PSScriptRoot "..\web"
$dst = Join-Path $PSScriptRoot "..\..\gad-web"

if (-not (Test-Path $dst)) { New-Item -ItemType Directory $dst | Out-Null }

# Removes the old files (except .git and fw, the device updates) and copies everything again
Get-ChildItem $dst -Force | Where-Object { $_.Name -ne ".git" -and $_.Name -ne "fw" } | Remove-Item -Recurse -Force
Copy-Item (Join-Path $src "*") $dst -Recurse -Force
Remove-Item (Join-Path $dst "protocol.test.js") -Force

# .nojekyll: GitHub Pages serves the files as they are
New-Item -ItemType File (Join-Path $dst ".nojekyll") -Force | Out-Null
Set-Content (Join-Path $dst "robots.txt") "User-agent: *`nDisallow: /" -Encoding ascii
Set-Content (Join-Path $dst "README.md") "# gad-web`n`nStatic web app. Source lives elsewhere." -Encoding ascii

Write-Host "Page copied to $((Resolve-Path $dst).Path)"
