@powershell -NoProfile -Command "Set-Clipboard (Get-Content '%~dp0..\cle.txt' -Raw).Trim()" && echo La cle est dans le presse-papiers : colle-la dans la page du NanoTete. && timeout /t 5 >nul
