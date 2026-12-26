# puts the pictures of one or more runs on one sheet: sheet.ps1 -Prefix a,b
param([string]$Prefix)
Add-Type -AssemblyName System.Drawing
$dir = Resolve-Path "$PSScriptRoot\..\out\shots"
$rows = @(); foreach ($p in $Prefix -split ",") { $rows += ,@(Get-ChildItem $dir -Filter "${p}_*.png" | Where-Object { $_.BaseName -match "^${p}_\d+$" } | Sort-Object { [int]($_.BaseName -replace ".*_", "") }) }
$n = ($rows | ForEach-Object { $_.Count } | Measure-Object -Maximum).Maximum
$b = New-Object System.Drawing.Bitmap ([int](400 * $n)), ([int](325 * $rows.Count)); $g = [System.Drawing.Graphics]::FromImage($b); $y = 0
foreach ($r in $rows) { $x = 0; foreach ($f in $r) { $i = [System.Drawing.Image]::FromFile($f.FullName); $g.DrawImage($i, $x, $y, 400, 324); $i.Dispose(); $x += 400 }; $y += 325 }
$b.Save("$dir\sheet.png"); $b.Dispose()
