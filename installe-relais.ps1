# Lance le relais a chaque ouverture de session (tache planifiee "NanoTete relais"). -Retire pour l'enlever.
param([switch]$Retire)
$nom = 'NanoTete relais'
Stop-ScheduledTask $nom -ErrorAction SilentlyContinue
if ($Retire) { Unregister-ScheduledTask $nom -Confirm:$false; "$nom : retire"; exit }
$py = (Get-Command python -ErrorAction Stop).Source; $pyw = Join-Path (Split-Path $py) 'pythonw.exe'; if (-not (Test-Path $pyw)) { throw 'pythonw.exe introuvable' }
$a = New-ScheduledTaskAction -Execute $pyw -Argument "`"$PSScriptRoot\relais.py`"" -WorkingDirectory $PSScriptRoot
$d = New-ScheduledTaskTrigger -AtLogOn -User "$env:USERDOMAIN\$env:USERNAME"
$r = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit ([TimeSpan]::Zero) -RestartCount 10 -RestartInterval (New-TimeSpan -Minutes 1) -StartWhenAvailable -MultipleInstances IgnoreNew
Register-ScheduledTask $nom -Action $a -Trigger $d -Settings $r -Description 'NanoTete : IA, impressions, meteo, actualites et agenda pour le TO7' -Force | Out-Null
Start-ScheduledTask $nom; Start-Sleep 3; "$nom : " + (Get-ScheduledTask $nom).State
