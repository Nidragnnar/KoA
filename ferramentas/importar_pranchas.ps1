# Importa as pranchas geradas no Higgsfield (1.29): recorta cada desenho e grava em 2x com o nome do sprite
# Uso: .\ferramentas\importar_pranchas.ps1 -Origem <pasta das pranchas> [-Destino Assets\Arte] [-So <parte do nome da prancha>]
# A lista do que há em cada prancha, linha por linha, está em arte_fonte\higgsfield.json (e o pedido usado em cada uma)
param([Parameter(Mandatory)][string]$Origem, [string]$Destino, [string]$So = "")
$ErrorActionPreference = "Stop"
$raiz = Split-Path $PSScriptRoot
if (-not $Destino) { $Destino = "$raiz\Assets\Arte" }
New-Item -ItemType Directory -Force $Destino | Out-Null
Add-Type -AssemblyName System.Drawing
if (-not ("Pranchas" -as [type])) { Add-Type -Path "$PSScriptRoot\Pranchas.cs" -ReferencedAssemblies System.Drawing, System.Core }
$atlas = [IO.File]::ReadAllText("$raiz\Assets\Sprites\atlas.json") | ConvertFrom-Json
$lista = [IO.File]::ReadAllText("$raiz\arte_fonte\higgsfield.json") | ConvertFrom-Json

function Tamanho($sprite) {  # o dobro do tamanho no mundo
    $r = $atlas.$sprite; if (-not $r) { throw "sprite inexistente no atlas: $sprite" }
    $d = if ($r.d) { $r.d } else { 1 }
    return @([int]($r.w / $d * 2), [int]($r.h / $d * 2))
}
$total = 0
$escalas = @{}  # altura final de cada pessoa parada, para o ataque sair do mesmo tamanho do passo
foreach ($p in $lista.pranchas) {
    if ($So -and $p.arquivo -notmatch $So) { continue }
    $linhas = @($p.linhas | ForEach-Object { , @($_ -split '\s+' | Where-Object { $_ }) })
    $pecas = if ($p.grade) { [Pranchas]::SepararGrade("$Origem\$($p.arquivo).png", $linhas[0].Count, $linhas.Count) } else { [Pranchas]::Separar("$Origem\$($p.arquivo).png", [int[]]@($linhas | ForEach-Object { $_.Count })) }
    $i = 0; $itens = foreach ($l in 0..($linhas.Count - 1)) { foreach ($n in $linhas[$l]) { [pscustomobject]@{ nome = $n; linha = $l; peca = $pecas[$i] }; $i++ } }
    if ($p.modo -eq "pessoa") {  # todos os quadros na mesma escala
        $t = Tamanho $itens[0].nome
        if ($p.igual) { $e = $escalas[$p.igual] / $itens[0].peca.H }
        else {
            $alto = ($itens | ForEach-Object { $_.peca.H } | Measure-Object -Maximum).Maximum
            $e = ($t[1] - 2) / $alto; $escalas[$p.arquivo] = $e * $itens[0].peca.H
        }
        foreach ($s in $itens) { [Pranchas]::Gravar($s.peca, $t[0], $t[1], $e, $e, $true, $true, $false, "$Destino\$($s.nome).png"); $total++ }
        continue
    }
    if ($p.modo -eq "povos") {  # 1.39: cada emissário parado de frente, de costas e de lado (com um passo); os outros quadros saem daí
        $e = 46 / ($itens | Where-Object { $_.linha -lt 5 } | ForEach-Object { $_.peca.H } | Measure-Object -Maximum).Maximum
        foreach ($g in $itens | Where-Object { $_.nome -ne '-' } | Group-Object nome) {
            $n = $g.Name; $ee = $e
            foreach ($m in $p.menores.PSObject.Properties) { if ($n -match $m.Name) { $ee = $e * $m.Value } }
            if ($n -notmatch '_$') { $t = Tamanho $n; [Pranchas]::Gravar($g.Group[0].peca, $t[0], $t[1], $ee, $ee, $true, $true, $false, "$Destino\$n.png"); $total++; continue }
            $t = Tamanho "${n}0"
            foreach ($q in 0, 2) { [Pranchas]::Gravar($g.Group[0].peca, $t[0], $t[1], $ee, $ee, $true, $true, $false, "$Destino\$n$q.png") }
            foreach ($q in 1, 3) {
                if ($g.Count -gt 1) { [Pranchas]::Gravar($g.Group[1].peca, $t[0], $t[1], $ee, $ee, $true, $true, $false, "$Destino\$n$q.png") }
                else { [Pranchas]::Passo("$Destino\${n}0.png", ($q -eq 1), "$Destino\$n$q.png") }
            }
            $total += 4
        }
        continue
    }
    if ($p.modo -eq "poses") {  # 1.33: o primeiro desenho é o personagem parado e só dá a escala (a altura do sprite "igual")
        $b = [Drawing.Bitmap]::FromFile("$Destino\$($p.igual).png")
        $ys = foreach ($y in 0..($b.Height - 1)) { foreach ($x in 0..($b.Width - 1)) { if ($b.GetPixel($x, $y).A -gt 0) { $y; break } } }
        $b.Dispose()
        $e = ($ys[-1] - $ys[0] - 1) / $itens[0].peca.H
        foreach ($s in $itens | Where-Object { $_.nome -ne '-' }) { $n = $s.nome.TrimEnd('!'); $t = Tamanho $n; [Pranchas]::Gravar($s.peca, $t[0], $t[1], $e, $e, $true, $true, ($n -ne $s.nome), "$Destino\$n.png"); $total++ }  # 1.35: "a!" = espelhado (todos olham para a direita)
        continue
    }
    foreach ($grupo in $itens | Where-Object { $_.nome -ne '-' } | Group-Object { if ($p.modo -eq "animacao") { $_.linha } else { $_.nome } }) {
        $t = Tamanho ($grupo.Group[0].nome -split '[+~!]')[0]
        $larg = ($grupo.Group | ForEach-Object { $_.peca.W } | Measure-Object -Maximum).Maximum
        $alt = ($grupo.Group | ForEach-Object { $_.peca.H } | Measure-Object -Maximum).Maximum
        $borda = if ($p.contorno) { 2 } else { 0 }
        $ex = ($t[0] - $borda) / $larg; $ey = ($t[1] - $borda) / $alt
        if ($p.modo -ne "esticar") { $ex = $ey = [math]::Min($ex, $ey) }
        foreach ($s in $grupo.Group) {
            $nomes, $baixo = $s.nome -split '~'
            if ($baixo) { [Pranchas]::Gravar($s.peca, $t[0], $t[1], $ex, ($ey * (1 - 2 / ($s.peca.H * $ey))), $false, [bool]$p.contorno, $false, "$Destino\$baixo.png"); $total++ }  # "a~b" = b 2 px mais baixo (respira)
            foreach ($nome in $nomes -split '\+') {  # "a+b" = o mesmo desenho em dois sprites
                if ($p.modo -eq "emendar") { [Pranchas]::Emendar($s.peca, $t[0], $t[1], "$Destino\$nome.png") }
                else { [Pranchas]::Gravar($s.peca, $t[0], $t[1], $ex, $ey, ($p.modo -eq "animacao"), [bool]$p.contorno, $nome.EndsWith('!'), "$Destino\$($nome.TrimEnd('!')).png") }
                $total++
            }
        }
    }
}
foreach ($c in $lista.chaos) {  # texturas: 16 variantes que emendam num bloco de 4x4
    if ($So -and $c.arquivo -notmatch $So) { continue }
    [Pranchas]::Chao("$Origem\$($c.arquivo).png", "$Destino\$($c.sprite)_", [bool]$c.agua, $c.mistura, $(if ($c.cor) { [double[]]$c.cor } else { $null }), $c.corte, $c.contraste); $total += 16
}
"$total sprites gravados em $Destino"
