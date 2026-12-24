# Importa as ilustrações da interface geradas no Higgsfield (1.31): cenas, telas cheias, retratos, ícones e o brasão
# Uso: .\ferramentas\importar_cenas.ps1 -Origem <pasta das pranchas>
# O que há em cada prancha está em arte_fonte\cenas.json
param([Parameter(Mandatory)][string]$Origem, [string]$So = "")  # -So retratos_f: só essa prancha de retratos
$ErrorActionPreference = "Stop"
$inicio = Get-Date
$raiz = Split-Path $PSScriptRoot
$ui = "$raiz\Assets\UI"; $arte = "$raiz\Assets\Arte"
Add-Type -AssemblyName System.Drawing
if (-not ("Cenas" -as [type])) { Add-Type -Path "$PSScriptRoot\Cenas.cs" -ReferencedAssemblies System.Drawing, System.Core }
$l = [IO.File]::ReadAllText("$raiz\arte_fonte\cenas.json") | ConvertFrom-Json
function Destinos($nomes, $pasta) { [string[]]@($nomes | ForEach-Object { if ($_ -eq "-") { "-" } else { "$pasta\$_.png" } }) }

if (-not $So) {
foreach ($t in $l.telas) {
    [Cenas]::Redimensionar("$Origem\$($t.arquivo).png", "$ui\telas\$($t.nome).png", 1280, 720)
    if ($t.nome -like "era_*") { [Cenas]::Redimensionar("$Origem\$($t.arquivo).png", "$ui\cenas\$($t.nome).png", 480, 270) }
}
foreach ($g in $l.cenas) {
    $m = [Cenas]::Grade("$Origem\$($g.arquivo).png", 2, 2, (Destinos $g.nomes "$ui\cenas"), 480, 270, 3)
    if ($g.mini) { [void][Cenas]::Grade("$Origem\$($g.arquivo).png", 2, 2, (Destinos $g.nomes "$ui\cenas\mini"), 128, 72, 3) }
    "$($g.arquivo): $m"
}
}
foreach ($g in $l.retratos) {
    if ($So -and $g.arquivo -ne $So) { continue }
    $gc = if ($g.colunas) { $g.colunas } else { 4 }; $gl = if ($g.linhas) { $g.linhas } else { 3 }; $alinha = if ($g.topo) { 0 } else { 0.5 }
    $m = [Cenas]::Grade("$Origem\$($g.arquivo).png", $gc, $gl, (Destinos $g.nomes "$ui\retratos"), 136, 136, 3, $alinha)
    [void][Cenas]::Grade("$Origem\$($g.arquivo).png", $gc, $gl, (Destinos $g.nomes "$ui\retratos\mini"), 72, 72, 3, $alinha)
    "$($g.arquivo): $m"
}
if ($So) {
    Get-ChildItem "$ui\retratos" -Recurse -Filter *.png | Where-Object { $_.LastWriteTime -gt $inicio } | ForEach-Object { [Cenas]::Compactar($_.FullName) }
    return
}
foreach ($a in $l.adaptados) {  # 1.39: os emissários feitos a partir de retratos que já existem
    foreach ($s in "", "mini\") { [Cenas]::Adaptar("$ui\retratos\$s$($a.de).png", "$ui\retratos\$s$($a.nome).png", [bool]$a.barba, $a.cor[0], $a.cor[1], $a.cor[2]); [Cenas]::Compactar("$ui\retratos\$s$($a.nome).png") }
}
foreach ($n in $l.minis_de) { New-Item -ItemType Directory -Force "$ui\retratos\mini" | Out-Null; [Cenas]::Redimensionar("$ui\retratos\$n.png", "$ui\retratos\mini\$n.png", 72, 72) }
foreach ($g in $l.icones) { [Cenas]::Icones("$Origem\$($g.arquivo).png", $g.colunas, $g.linhas, (Destinos $g.nomes "$ui\itens"), $g.lado, $false) }
$s = $l.simbolos
[Cenas]::Icones("$Origem\$($s.arquivo).png", $s.colunas, $s.linhas, (Destinos @($s.nomes | ForEach-Object { "simbolo_$_" }) $arte), 22, $true)
$b = $l.brasao; $n = $b.escudos.Count + 1
for ($i = 0; $i -lt $b.escudos.Count; $i++) { [Cenas]::Heraldica("$Origem\$($b.arquivo).png", $i, $n, $arte, "escudo_$($b.escudos[$i])", 44, 52, 0) }
[Cenas]::Heraldica("$Origem\$($b.arquivo).png", $b.escudos.Count, $n, $arte, "pano", 28, 44, $b.trave)
Get-ChildItem "$ui\telas", "$ui\cenas", "$ui\retratos" -Recurse -Filter *.png | Where-Object { $_.LastWriteTime -gt $inicio } | ForEach-Object { [Cenas]::Compactar($_.FullName) }
foreach ($lado in 64, 256) { [Cenas]::Icones("$Origem\icone.png", 1, 1, [string[]]@("$arte\app\icone_$lado.png"), $lado, $false) }
$total = (Get-ChildItem $ui -Recurse -Filter *.png | Measure-Object Length -Sum)
"$($total.Count) imagens em Assets\UI, $([math]::Round($total.Sum / 1MB, 1)) MB"