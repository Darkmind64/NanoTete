# Imprime un texte (.txt) ou une image (.bmp) sur l'imprimante donnee, ou celle par defaut de Windows. -Fichier : sortie vers un fichier (essais)
param([Parameter(Mandatory)][string]$Source, [string]$Titre = '', [string]$Imprimante, [string]$Fichier, [int]$Copies = 1)
$ErrorActionPreference = 'Stop'
try {
    Add-Type -AssemblyName System.Drawing
    $doc = New-Object Drawing.Printing.PrintDocument
    $doc.PrintController = New-Object Drawing.Printing.StandardPrintController      # pas de fenetre
    $doc.DocumentName = "NanoTete $Titre"
    if ($Imprimante) { $doc.PrinterSettings.PrinterName = $Imprimante }
    $doc.PrinterSettings.Copies = $Copies
    if ($Fichier) { $doc.PrinterSettings.PrintToFile = $true; $doc.PrinterSettings.PrintFileName = $Fichier }
    if (-not $doc.PrinterSettings.IsValid) { throw "imprimante introuvable : $($doc.PrinterSettings.PrinterName)" }
    foreach ($t in $doc.PrinterSettings.PaperSizes) { if ($t.Kind -eq 'A4') { $doc.DefaultPageSettings.PaperSize = $t; break } }
    $doc.DefaultPageSettings.Margins = New-Object Drawing.Printing.Margins 60, 50, 50, 50
    $S = @{ police = New-Object Drawing.Font 'Consolas', 10; petite = New-Object Drawing.Font 'Consolas', 8; page = 0; n = 0; pages = $null; image = $null; titre = $Titre }
    if ($Source -match '\.bmp$') { $S.image = [Drawing.Image]::FromFile($Source) }
    else {                                                                          # 80 colonnes, saut de page sur FF
        $S.L = New-Object Collections.Generic.List[string]
        foreach ($l in ([IO.File]::ReadAllText($Source) -replace "`f", "`n`f`n").Split("`n")) { $l = $l.TrimEnd("`r"); do { $k = [Math]::Min(80, $l.Length); $S.L.Add($l.Substring(0, $k)); $l = $l.Substring($k) } while ($l.Length) }
        while ($S.L.Count -gt 1 -and $S.L[$S.L.Count - 1].Trim() -eq '') { $S.L.RemoveAt($S.L.Count - 1) }
    }
    $doc.add_PrintPage({ param($o, $e)
        $g = $e.Graphics; $m = $e.MarginBounds; $S.page++; $y = $m.Top
        $g.DrawString("Nanoreseau - $($S.titre) - page $($S.page)", $S.petite, [Drawing.Brushes]::Gray, $m.Left, $m.Bottom + 5)
        if ($S.image) {
            $g.InterpolationMode = 'NearestNeighbor'; $g.PixelOffsetMode = 'Half'
            $g.DrawImage($S.image, (New-Object Drawing.Rectangle $m.Left, $y, $m.Width, ([int]($m.Width * $S.image.Height / $S.image.Width)))); $e.HasMorePages = $false; return
        }
        $h = $S.police.GetHeight($g)
        while ($S.n -lt $S.L.Count -and $y + $h -le $m.Bottom) {
            $l = $S.L[$S.n]; $S.n++
            if ($l -eq "`f") { break }
            $g.DrawString($l, $S.police, [Drawing.Brushes]::Black, [single]$m.Left, [single]$y, [Drawing.StringFormat]::GenericTypographic); $y += $h
        }
        $e.HasMorePages = $S.n -lt $S.L.Count
    })
    $doc.Print()
    if ($S.image) { $S.image.Dispose() }
} catch { [Console]::Error.WriteLine($_.Exception.Message); exit 1 }
