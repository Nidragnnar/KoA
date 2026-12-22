# Importa um pacote de arte desenhada maior que o jogo (ex.: 128 px por objeto, 112 px por quadro de personagem)
# Uso: .\ferramentas\importar_arte.ps1 -Origem <pasta do pacote descompactado> [-Destino Assets\Arte] [-Densidade 2]
# -Densidade 2 (padrão): grava no dobro do tamanho do sprite (arte em 2x, com todo o detalhe); 1: no tamanho do sprite
# Corta a margem, reduz para o tamanho exato do sprite (base no meio da borda de baixo), deixa o alfa duro e põe o contorno escuro.
# Personagens e animações usam a mesma área e escala em todos os quadros (o boneco não muda de tamanho ao andar).
param([Parameter(Mandatory)][string]$Origem, [string]$Destino, [int]$Densidade = 2)
$ErrorActionPreference = "Stop"
$raiz = Split-Path $PSScriptRoot
if (-not $Destino) { $Destino = "$raiz\Assets\Arte" }
New-Item -ItemType Directory -Force $Destino | Out-Null
Add-Type -AssemblyName System.Drawing
if (-not ("ImportarArte" -as [type])) { Add-Type -Path "$PSScriptRoot\ImportarArte.cs" -ReferencedAssemblies System.Drawing }
$atlas = [IO.File]::ReadAllText("$raiz\Assets\Sprites\atlas.json") | ConvertFrom-Json
$CONTORNO = 0x16110F

# Os arquivos do pacote (sem as cópias ampliadas "_448")
$fontes = @{}
Get-ChildItem $Origem -Recurse -Filter *.png | Where-Object { $_.BaseName -notmatch '_448$' } | ForEach-Object { $fontes[$_.BaseName] = $_.FullName }
$feitos = New-Object System.Collections.Generic.List[string]

function Tamanho($sprite) {  # o tamanho no mundo (o atlas guarda pixels; "d" é a densidade de quem já está em 2x) vezes a densidade pedida
    $r = $atlas.$sprite; if (-not $r) { throw "sprite inexistente no atlas: $sprite" }
    $d = if ($r.d) { $r.d } else { 1 }
    return @([int]($r.w / $d * $Densidade), [int]($r.h / $d * $Densidade))
}
function Uniao([string[]]$arquivos) {  # a área com desenho somando vários quadros
    $u = $null
    foreach ($a in $arquivos) { $r = [ImportarArte]::Conteudo($a); $u = if ($u) { [Drawing.Rectangle]::Union($u, $r) } else { $r } }
    return $u
}
# Um grupo que precisa de área e escala iguais: pares (sprite do jogo, arquivo do pacote); a área vem dos arquivos de referência
function Grupo($pares, [string[]]$referencia, [bool]$contorno = $true) {
    $area = Uniao $referencia
    $t = Tamanho $pares[0][0]
    $escala = [math]::Min($t[0] / $area.Width, $t[1] / $area.Height)
    foreach ($p in $pares) {
        $t = Tamanho $p[0]
        [ImportarArte]::Converter($p[1], $area, $t[0], $t[1], $escala, $contorno, $CONTORNO, "$Destino\$($p[0]).png")
        $feitos.Add($p[0])
    }
}
function Sozinho($sprite, $arquivo = $null) {
    if (-not $arquivo) { $arquivo = $fontes[$sprite] }
    if (-not $arquivo) { return }
    $t = Tamanho $sprite
    [ImportarArte]::Converter($arquivo, [ImportarArte]::Conteudo($arquivo), $t[0], $t[1], 0, $true, $CONTORNO, "$Destino\$sprite.png")
    $feitos.Add($sprite)
}

# ---------- Chão: o tile inteiro reduzido ----------
# Só grama, terra e lama: a água, a calçada e o muro do pacote viram ruído reduzidos (perdem o azul e as lajes)
foreach ($n in $fontes.Keys | Where-Object { $_ -match '^terreno_[012]_\d$' }) {
    $t = Tamanho $n
    [ImportarArte]::Tile($fontes[$n], $t[0], $t[1], "$Destino\$n.png")
    $feitos.Add($n)
}
foreach ($tipo in 0..2) {  # as 4 variantes de cada chão com a mesma cor média
    $variantes = @(0..3 | ForEach-Object { "$Destino\terreno_${tipo}_$_.png" } | Where-Object { Test-Path $_ })
    if ($variantes.Count -gt 1) { [ImportarArte]::Igualar([string[]]$variantes) }
    if ($variantes.Count -eq 4 -and $fontes["terreno_${tipo}_0"]) { foreach ($v in 4..15) { Copy-Item $variantes[$v % 4] "$Destino\terreno_${tipo}_$v.png" -Force } }  # 1.29: o chão tem 16 pedaços
}

# ---------- Natureza e objetos que funcionam vistos de cima ----------
# Fora daqui ficam os desenhados a 45° (casas, banca, banco, baús, caixote, canteiros, carroças, cercas, mesa, mural, píer, hortas,
# poço, fonte, lenha, um dos túmulos), as "pista" (no jogo são o fragmento no chão) e os estandartes (o jogo desenha o brasão neles)
$soltos = 'arbusto_0', 'arbusto_1', 'arvore_morta_0', 'arvore_morta_1', 'arvore_morta_2', 'pinheiro_0', 'pinheiro_1', 'outono_0', 'toco',
          'rocha_0', 'rocha_1', 'capim_0', 'capim_1', 'flores_0', 'flores_1', 'cogumelos', 'tronco_caido', 'poca', 'barril', 'espantalho',
          'entulho', 'meteorito', 'meteorito_aberto', 'cristal', 'coroa_cristal', 'lampiao', 'lanterna_festa', 'poste_cristal'
foreach ($n in $soltos) { Sozinho $n }

# Animações: a mesma área para todos os quadros; o quadro apagado do pacote vira um aceso (a chama não pisca apagando)
$anims = @{
    'tocha'    = @(@('tocha_0', 'tocha_0'), @('tocha_1', 'tocha_1'), @('tocha_2', 'tocha_0'))
    'braseiro' = @(@('braseiro_0', 'braseiro_0'), @('braseiro_1', 'braseiro_1'), @('braseiro_2', 'braseiro_0'))
    'fogueira' = @(@('fogueira_0', 'fogueira_0'), @('fogueira_1', 'fogueira_1'), @('fogueira_2', 'fogueira_2'), @('fogueira_3', 'fogueira_1'))
}
foreach ($k in $anims.Keys) {
    if (-not $fontes["${k}_0"]) { continue }
    $pares = $anims[$k] | ForEach-Object { , @($_[0], $fontes[$_[1]]) }
    Grupo $pares ([string[]]($anims[$k] | ForEach-Object { $fontes[$_[1]] } | Select-Object -Unique))
}
# Plantas da horta: a escala do pé maduro, para a muda nascer pequena
foreach ($p in 'planta_nabo', 'planta_trigo', 'planta_abobora') {
    if (-not $fontes["${p}_2"]) { continue }
    $pares = 0..2 | ForEach-Object { , @("${p}_$_", $fontes["${p}_$_"]) }
    Grupo $pares ([string[]]@($fontes["${p}_0"], $fontes["${p}_1"], $fontes["${p}_2"]))
}

# ---------- Gente e bichos ----------
# A área vem dos quadros de andar (as 3 direções); golpe e espada usam a mesma área (o que passar do quadro é cortado)
function Pessoa($prefixo) {
    $andar = foreach ($d in 'baixo', 'cima', 'lado') { foreach ($i in 0..3) { $fontes["${prefixo}_${d}_$i"] } }
    $andar = [string[]]($andar | Where-Object { $_ })
    if ($andar.Count -eq 0) { return }
    $pares = foreach ($d in 'baixo', 'cima', 'lado') {
        foreach ($i in 0..3) { if ($fontes["${prefixo}_${d}_$i"]) { , @("${prefixo}_${d}_$i", $fontes["${prefixo}_${d}_$i"]) } }
        if ($prefixo -eq 'heroi') {
            foreach ($i in 0..1) { if ($fontes["heroi_${d}_espada_$i"]) { , @("heroi_${d}_espada_$i", $fontes["heroi_${d}_espada_$i"]) } }
            # 4 quadros de trabalho no pacote, 2 no jogo
            if ($fontes["heroi_${d}_golpe_0"]) { , @("heroi_${d}_golpe_0", $fontes["heroi_${d}_golpe_0"]); , @("heroi_${d}_golpe_1", $fontes["heroi_${d}_golpe_2"]) }
        }
    }
    Grupo @($pares) $andar
}
Pessoa 'heroi'
foreach ($m in 'bram', 'edda', 'maelis', 'oswin', 'tilda', 'corvin') { Pessoa "npc_$m" }
foreach ($a in 0..3) { Pessoa "aldeao_$a" }
# O soldado e os bichos usam 2 quadros andando de lado
if ($fontes['soldado_lado_0']) { Grupo @(@('soldado_0', $fontes['soldado_lado_0']), @('soldado_1', $fontes['soldado_lado_2'])) ([string[]](0..3 | ForEach-Object { $fontes["soldado_lado_$_"] })) }
foreach ($b in 'galinha', 'vaca') {
    if ($fontes["${b}_0"]) { Grupo @(@("${b}_0", $fontes["${b}_0"]), @("${b}_1", $fontes["${b}_2"])) ([string[]](0..3 | ForEach-Object { $fontes["${b}_$_"] } | Where-Object { $_ })) }
}

"{0} sprites importados para {1}" -f $feitos.Count, $Destino
$fora = $fontes.Keys | Where-Object { $_ -notin $feitos -and $_ -notmatch '_(esquerda|magia|morte)_|_golpe_[13]$|_(baixo|cima)_\d$' } | Sort-Object
"Ficaram de fora ({0}): {1}" -f @($fora).Count, ($fora -join ', ')
