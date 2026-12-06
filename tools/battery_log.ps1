# Reads the battery log from the device connected with the cable.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\battery_log.ps1 -Port COM5
param([string]$Port = "COM5", [int]$Sec = 8)
$p = New-Object IO.Ports.SerialPort $Port, 115200
$p.DtrEnable = $true
$p.ReadBufferSize = 200000
$p.Open()
$p.Write("B")
$o = ""
$end = (Get-Date).AddSeconds($Sec)
while ((Get-Date) -lt $end -and $o -notmatch "BATTLOG end[^\n]*\n") { $o += $p.ReadExisting(); Start-Sleep -Milliseconds 100 }
$p.Close()
($o -split "`r?`n") | Where-Object { $_ -match "^BATTLOG" }
