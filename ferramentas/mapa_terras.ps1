# Desenha o fundo do mapa das Terras (1.34) a partir dos lugares e rotas de Data\World\mundo.json
# Uso: .\ferramentas\mapa_terras.ps1
$ErrorActionPreference = "Stop"
$raiz = Split-Path $PSScriptRoot
Add-Type -AssemblyName System.Drawing
if (-not ("MapaTerras" -as [type])) { Add-Type -Path "$PSScriptRoot\MapaTerras.cs" -ReferencedAssemblies System.Drawing, System.Core }
$m = ([IO.File]::ReadAllText("$raiz\Data\World\mundo.json") | ConvertFrom-Json).mapa
[string[]]$ids = $m.lugares | ForEach-Object { $_.id }
[double[]]$pos = $m.lugares | ForEach-Object { $_.pos }
$linhas = New-Object 'System.Collections.Generic.List[double[]]'
foreach ($r in @($m.rotas.PSObject.Properties | ForEach-Object { , $_.Value }) + @($m.trilhas)) { $linhas.Add([double[]]@($r | ForEach-Object { $_ })) }
[MapaTerras]::Desenhar("$raiz\Assets\Arte", "$raiz\Assets\UI\cenas\mapa_terras.png", $ids, $pos, $linhas.ToArray())
"mapa: Assets\UI\cenas\mapa_terras.png ($($ids.Count) lugares, $($linhas.Count) caminhos)"