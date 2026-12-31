# Met a jour le firmware par le WiFi : maj.ps1 fichier.bin (le .crc doit etre a cote)
param([string]$Bin = (Join-Path $PSScriptRoot 'nanotete_sniffer.bin'), [string]$Hote)
$racine = Split-Path $PSScriptRoot
if (-not $Hote) { $Hote = (Get-Content (Join-Path $racine 'ip.txt') -Raw).Trim() }
$h = @{ 'X-Cle' = (Get-Content (Join-Path $racine 'cle.txt') -Raw).Trim(); 'X-Crc32' = (Get-Content ($Bin -replace '\.bin$', '.crc') -Raw).Trim() }
(Invoke-WebRequest "http://$Hote/ota" -Method Post -Headers $h -InFile $Bin -ContentType 'application/octet-stream' -UseBasicParsing -TimeoutSec 90).Content
