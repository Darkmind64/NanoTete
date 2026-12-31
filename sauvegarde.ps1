# Sauvegarde toutes les disquettes du Pico dans ..\sauvegardes (30 dernieres gardees). Restauration : deposer le .zip dans l'onglet Disques.
param([string]$Hote)
$racine = Split-Path $PSScriptRoot
$dest = Join-Path $racine 'sauvegardes'; New-Item -ItemType Directory -Force $dest | Out-Null
if (-not $Hote) { $Hote = (Get-Content (Join-Path $racine 'ip.txt') -Raw).Trim() }
function Note($t) { $l = (Get-Date -Format 'yyyy-MM-dd HH:mm') + '  ' + $t; Add-Content (Join-Path $dest 'journal.txt') $l -Encoding UTF8; Write-Output $l }
function Prend($u) {
    foreach ($i in 1..8) { try { $w = New-Object Net.WebClient; return , $w.DownloadData("http://$Hote/$u") } catch { $e = $_; Start-Sleep -Milliseconds (500 * $i) } }
    throw $e
}
$tmp = Join-Path $dest 'en-cours.tmp'
try {
    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $d = [Text.Encoding]::UTF8.GetString((Prend 'disques')) | ConvertFrom-Json
    if (-not $d.disques) { throw 'liste des disquettes vide' }
    $L = [ordered]@{ 'nanotete.json' = [Text.Encoding]::UTF8.GetBytes((@{ montage = @($d.montage); disques = @($d.disques | ForEach-Object nom) } | ConvertTo-Json -Compress)) }
    foreach ($x in $d.disques) { foreach ($f in $x.f) {
        $u = "fichier?d=" + [uri]::EscapeDataString($x.nom) + "&f=" + [uri]::EscapeDataString($f[0]); $m = New-Object IO.MemoryStream
        do { $p = Prend "$u&o=$($m.Length)"; $m.Write($p, 0, $p.Length) } while ($p.Length -eq 65536)      # gros fichiers : par morceaux de 64 Ko
        $b = $m.ToArray()
        if ($b.Length -lt $f[1]) { throw "$($x.nom)/$($f[0]) incomplet" }
        $L["$($x.nom)/$($f[0])"] = $b
    } }
    $sha = [Security.Cryptography.SHA256]::Create()
    $vu = ($L.GetEnumerator() | Sort-Object Name | Where-Object Name -ne 'nanotete.json' | ForEach-Object { $_.Name + [BitConverter]::ToString($sha.ComputeHash([byte[]]$_.Value)) }) -join "`n"
    $vu = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($vu + ($d.montage -join ','))))
    $marque = Join-Path $dest 'derniere.txt'
    if ((Test-Path $marque) -and (Get-Content $marque -Raw).Trim() -eq $vu -and (Get-ChildItem $dest -Filter 'nanotete-*.zip')) { Note 'rien de nouveau'; exit 0 }
    if (Test-Path $tmp) { Remove-Item $tmp }
    $z = [IO.Compression.ZipFile]::Open($tmp, 'Create')
    foreach ($k in $L.Keys) { $s = $z.CreateEntry($k).Open(); $s.Write($L[$k], 0, $L[$k].Length); $s.Close() }
    $z.Dispose()
    $nom = 'nanotete-' + (Get-Date -Format 'yyyy-MM-dd-HHmm') + '.zip'
    Move-Item $tmp (Join-Path $dest $nom) -Force
    Set-Content $marque $vu -Encoding ascii
    Get-ChildItem $dest -Filter 'nanotete-*.zip' | Sort-Object Name -Descending | Select-Object -Skip 30 | Remove-Item
    Note "$nom : $($L.Count - 1) fichiers"
} catch { Note "ECHEC : $($_.Exception.Message)"; if ($z) { $z.Dispose() }; exit 1 }
