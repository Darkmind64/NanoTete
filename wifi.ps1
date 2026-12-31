# Configure le WiFi du NanoTete par USB. Le mot de passe est tape ici et va directement au Pico.
$racine = Split-Path $PSScriptRoot
$cleF = Join-Path $racine 'cle.txt'
if (-not (Test-Path $cleF)) {
    $b = New-Object byte[] 12
    $r = [Security.Cryptography.RandomNumberGenerator]::Create(); $r.GetBytes($b)
    Set-Content -Path $cleF -Value (($b | ForEach-Object { $_.ToString('x2') }) -join '') -Encoding ascii -NoNewline
}
$cle = (Get-Content $cleF -Raw).Trim()
function Port {
    $d = Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match 'VID_2E8A' -and $_.Name -match '\(COM\d+\)' } | Select-Object -First 1
    if ($d) { [regex]::Match($d.Name, 'COM\d+').Value }
}
function Ouvre($n) {
    $p = New-Object System.IO.Ports.SerialPort $n, 115200
    $p.Encoding = New-Object Text.UTF8Encoding $false
    $p.DtrEnable = $true; $p.Open(); $p
}
$n = Port
if (-not $n) { Write-Host 'Pico introuvable en USB'; return }
try { $p = Ouvre $n } catch { Write-Host "Port $n occupe : ferme le moniteur puis relance."; return }
Write-Host 'Recherche des reseaux 2,4 GHz...'
$p.Write('s'); Start-Sleep 5; Write-Host $p.ReadExisting()
$ssid = Read-Host 'Nom du WiFi (respecter les majuscules)'
$sec = Read-Host 'Mot de passe WiFi' -AsSecureString
$ptr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($sec)
$p.Write([string][char]1 + $ssid + "`t" + [Runtime.InteropServices.Marshal]::PtrToStringBSTR($ptr) + "`t" + $cle + "`n")
[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr)
Start-Sleep -Milliseconds 300
try { $p.Close() } catch {}
Write-Host 'Envoye. Connexion en cours (30 s au plus)...'
Start-Sleep 6
$fin = (Get-Date).AddSeconds(35); $txt = ''; $p = $null
while ((Get-Date) -lt $fin -and $txt -notmatch 'connecte, http\S+') {
    try { if (-not $p) { $n = Port; if ($n) { $p = Ouvre $n } } ; if ($p) { $txt += $p.ReadExisting() } } catch { $p = $null }
    Start-Sleep -Milliseconds 500
}
if ($p) { $p.Close() }
if ($txt -match 'http://(\d+\.\d+\.\d+\.\d+)/') {
    Set-Content (Join-Path $racine 'ip.txt') $Matches[1] -Encoding ascii -NoNewline
    Write-Host "OK : http://$($Matches[1])/  - tu peux debrancher le Pico." -ForegroundColor Green
} else { Write-Host $txt; Write-Host 'Pas de connexion : verifie le nom et le mot de passe, puis relance.' -ForegroundColor Yellow }
