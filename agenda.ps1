# Relie un agenda au TO7 : colle ici l'adresse secrete au format iCal. Elle reste sur ce PC, dans relais.json.
$f = Join-Path (Split-Path $PSScriptRoot) 'relais.json'
Write-Host "Google Agenda, sur ordinateur : Parametres, clique ton agenda a gauche, puis 'Adresse secrete au format iCal'.`nQuiconque possede cette adresse peut lire l'agenda : ne la partage pas.`n"
$u = (Read-Host 'Adresse iCal (vide pour retirer l''agenda)').Trim() -replace '^webcal:', 'https:'
if ($u) {
    try { $t = (New-Object Net.WebClient).DownloadString($u) } catch { Write-Host "Adresse refusee : $($_.Exception.Message)"; Read-Host 'Entree pour fermer'; exit 1 }
    if ($t -notmatch 'BEGIN:VCALENDAR') { Write-Host 'Cette adresse ne donne pas un agenda.'; Read-Host 'Entree pour fermer'; exit 1 }
}
$r = if (Test-Path $f) { Get-Content $f -Raw -Encoding UTF8 | ConvertFrom-Json } else { New-Object psobject }
$r | Add-Member -NotePropertyName agenda -NotePropertyValue $u -Force
[IO.File]::WriteAllText($f, ($r | ConvertTo-Json), (New-Object Text.UTF8Encoding $false))
Write-Host $(if ($u) { "C'est fait : choix 3 du programme INFOS sur le TO7." } else { 'Agenda retire.' }); Read-Host 'Entree pour fermer'
