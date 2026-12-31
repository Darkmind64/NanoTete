# Moniteur NanoTete : trouve le Pico, affiche et enregistre. Touches t/c/e/h transmises. Ctrl+C pour quitter.
$d = Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match 'VID_2E8A' -and $_.Name -match '\((COM\d+)\)' } | Select-Object -First 1
if (-not $d) { Write-Host 'Pico introuvable'; exit 1 }
$port = [regex]::Match($d.Name, 'COM\d+').Value
$log = Join-Path $PSScriptRoot ('capture_{0:yyyyMMdd_HHmmss}.txt' -f (Get-Date))
$p = New-Object System.IO.Ports.SerialPort $port, 115200
$p.DtrEnable = $true
$p.Open()
Write-Host "$port -> $log"
try {
    while ($true) {
        if ([Console]::KeyAvailable) { $p.Write([string][Console]::ReadKey($true).KeyChar) }
        $s = $p.ReadExisting()
        if ($s) { Write-Host -NoNewline $s; [IO.File]::AppendAllText($log, $s) }
        Start-Sleep -Milliseconds 20
    }
} finally { $p.Close() }
