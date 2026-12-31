# Copie sur le Pico les disquettes du dossier disques, a cote de ce dossier ou dedans (un sous-dossier = une disquette)
param([string]$Hote, [string[]]$Seulement)
$racine = Split-Path $PSScriptRoot
if (-not $Hote) { $Hote = (Get-Content (Join-Path $racine 'ip.txt') -Raw).Trim() }
$h = @{ 'X-Cle' = (Get-Content (Join-Path $racine 'cle.txt') -Raw).Trim() }
$dossier = Join-Path $racine 'disques'; if (-not (Test-Path $dossier)) { $dossier = Join-Path $PSScriptRoot 'disques' }
$ProgressPreference = 'SilentlyContinue'
function Ordre($u, $f) {
    foreach ($i in 1..5) {
        try {
            if ($f) { Invoke-WebRequest "http://$Hote/$u" -Method Post -Headers $h -InFile $f -ContentType 'application/octet-stream' -UseBasicParsing -TimeoutSec 30 | Out-Null }
            else { Invoke-WebRequest "http://$Hote/$u" -Method Post -Headers $h -Body '' -UseBasicParsing -TimeoutSec 30 | Out-Null }
            return $true
        } catch { $e = $_.Exception; if ($e.Response -and [int]$e.Response.StatusCode -eq 409) { return $false }; Start-Sleep -Milliseconds 400 }
    }
    $false
}
Get-ChildItem $dossier -Directory | Where-Object { -not $Seulement -or $Seulement -contains $_.Name } | ForEach-Object {
    $d = $_.Name; $ok = 0; $ko = @()
    Ordre "disque?d=$d" | Out-Null
    foreach ($f in Get-ChildItem $_.FullName -File) { if (Ordre "fichier?d=$d&f=$($f.Name)" $f.FullName) { $ok++ } else { $ko += $f.Name } }
    "$d : $ok fichiers" + $(if ($ko) { ", refus : $($ko -join ', ')" })
}
