# Guia de arte: vilarejo de Valdren (top-down 3/4)

Como desenhar arte nova para o vilarejo e fazê-la entrar no jogo.
Referência visual de tudo que existe hoje: as pranchas em `capturas/catalogo/hub` (geradas por `ferramentas/catalogo_hub.ps1`).

## 1. O formato

- **Vista de cima em três quartos (top-down 3/4).** O chão é uma grade quadrada vista de cima. Casas, árvores e pessoas aparecem de frente e um pouco de cima: a fachada e um pouco do telhado, o tronco e a copa. Nada de 45° (isso é isométrico).
- **Pixel art em 2× (versão 1.28).** O mundo é medido em unidades: tile de chão de 16×16 unidades, pessoas de 16×24. A arte é desenhada com **2 pixels por unidade**: o tile tem 32×32 px e a pessoa 32×48 px. A tela do jogo tem 1280×720 px e é ampliada até a janela. A arte antiga, de 1 pixel por unidade, continua funcionando (sai em blocos de 2×2).
- **Luz vindo de cima:** o alto (copa, telhado, cabeça) mais claro, a base mais escura. O jogo põe uma sombrinha no chão embaixo de pessoas e objetos.
- **Contorno escuro de 1 px** em volta de objetos e personagens (o chão não tem contorno). A cor usada hoje é `#16110F`.
- **Paleta:** a era das cinzas é sombria, com verdes escuros e frios, madeira escurecida, pedra úmida e névoa. Poucas cores por sprite: 8 a 16.

## 2. Regras para o arquivo entrar no jogo

1. **PNG com fundo transparente**, com o **nome exato do sprite** (as tabelas abaixo), na pasta `Assets/Arte`. Exemplo: `Assets/Arte/pinheiro_0.png`.
2. **O dobro do tamanho da tabela** (as tabelas dão o tamanho em unidades): um sprite de 16×24 vira um PNG de 32×48. O tamanho exato da tabela também é aceito (arte em 1×). Um PNG com outro tamanho é ignorado, e o jogo continua com o desenho antigo (o AssetGen avisa no log).
3. **O ponto de apoio é o meio da borda de baixo.** O jogo encosta essa borda no chão, no lugar do objeto. Por isso a base do objeto (o pé da árvore, a porta da casa, os pés da pessoa) deve tocar a última linha de pixels, centralizada.
4. **Desenhe só a era das cinzas.** As versões das outras eras (Despertar, Reino Renascido e Alta Fantasia) são geradas sozinhas, recolorindo a sua arte. As exceções são as peças que só existem numa era, como o poste de cristal; essas você desenha já com a cara daquela era.
5. **Personagens:** a direção "lado" olha para a **direita**. O jogo espelha para andar para a esquerda.
6. Depois de colocar os PNGs, rode `.\ferramentas\compilar.ps1 debug`: o atlas é refeito com a arte nova.

> Pacotes desenhados maiores (ex.: 128 px por objeto, 112 px por quadro de personagem) entram com `.\ferramentas\importar_arte.ps1 -Origem <pasta do pacote>`: ele corta a margem, reduz para o dobro do tamanho da tabela, põe o contorno e iguala a cor das variantes de chão.
> Pranchas com vários desenhos numa imagem (fundo transparente) entram com `.\ferramentas\importar_pranchas.ps1 -Origem <pasta>`; o que há em cada prancha fica em `arte_fonte/higgsfield.json`.
>
> As ilustrações das telas (cenas, retratos, itens, brasões e o ícone) entram com `.\ferramentas\importar_cenas.ps1 -Origem <pasta>`; o que há em cada prancha fica em `arte_fonte/cenas.json`.

## 3. O que desenhar

Os tamanhos das tabelas estão em **unidades**. O PNG tem o dobro: 32×48 vira 64×96 px.

Quando a tabela diz "N quadros", são N arquivos numerados a partir de 0 (por exemplo `tocha_0`, `tocha_1`, `tocha_2`).

### Chão (16×16 unidades = 32×32 px, 16 pedaços cada)

Desde a 1.29, cada chão é uma textura de 128×128 px sem costura, cortada em 4×4 pedaços: `terreno_0_0` a `terreno_0_3` são a primeira fileira, `terreno_0_4` a `terreno_0_7` a segunda, e assim por diante. O jogo monta o bloco de novo no mapa, e por isso pedras e tijolos podem passar de um pedaço para o outro. Quem tem só a textura inteira pode usar `importar_pranchas.ps1`, que corta e emenda as bordas. As bordas irregulares entre um chão e outro o jogo faz sozinho.

| Arquivos | O que é |
|---|---|
| `terreno_0_0` a `terreno_0_15` | Grama |
| `terreno_1_0` a `terreno_1_15` | Terra batida (as trilhas) |
| `terreno_2_0` a `terreno_2_15` | Lama (a estrada; vira calçada no Reino Renascido) |
| `terreno_3_0` a `terreno_3_15` | Água (um bloco de 2×2 pedaços em 4 quadros: 0 a 3 o primeiro quadro, 4 a 7 o segundo...) |
| `terreno_4_0` a `terreno_4_15` | Calçada de pedra (a praça) |
| `terreno_5_0` a `terreno_5_15` | Muro de pedra caído (sólido) |

### Natureza

| Sprite | Tamanho | Quadros | O que é |
|---|---|---|---|
| `arvore_morta_0`, `_1`, `_2` | 32×48 | 3 tipos | Árvores comuns (a 2 é meio seca) |
| `pinheiro_0`, `_1` | 32×48 | 2 tipos | Pinheiros |
| `outono_0` | 32×48 | 1 | Árvore de outono (vermelha e laranja) |
| `toco` | 16×16 | 1 | O que sobra da árvore cortada |
| `arbusto_0`, `_1` | 16×16 | 2 tipos | Arbustos secos |
| `rocha_0`, `_1` | 16×16 | 2 tipos | Pedras (dão pedra ao quebrar) |
| `capim_0`, `_1` | 16×16 | 2 tipos | Capim alto |
| `flores_0`, `_1` | 12×10 | 2 tipos | Florzinhas no chão |
| `cogumelos` | 12×10 | 1 | Cogumelos |
| `tronco_caido` | 32×16 | 1 | Tronco caído |
| `poca` | 24×12 | 1 | Poça d'água (rente ao chão) |

### Objetos e enfeites

| Sprite | Tamanho | Quadros | O que é |
|---|---|---|---|
| `tocha` | 8×20 | 3 (animação) | Tocha acesa |
| `braseiro` | 16×24 | 3 (animação) | Braseiro da entrada do castelo |
| `fogueira` | 16×20 | 4 (animação) | Fogueira da praça |
| `bau`, `bau_aberto` | 16×16 | 1 cada | Baú fechado e aberto |
| `tumulo_0`, `_1` | 16×20 | 2 tipos | Túmulos |
| `cerca_0`, `_1` | 16×16 | 2 tipos | Cerca quebrada |
| `poco` | 24×24 | 1 | Poço em ruínas |
| `fonte` | 32×28 | 1 | Fonte (o poço vira fonte no Reino Renascido) |
| `banca` | 40×34 | 1 | Banca do mercador |
| `banco` | 24×14 | 1 | Banco da praça |
| `mural` | 22×30 | 1 | Mural de avisos |
| `carroca` | 34×24 | 1 | Carroça |
| `carroca_quebrada` | 34×22 | 1 | Carroça tombada (era das cinzas) |
| `barril` | 12×16 | 1 | Barril |
| `caixote` | 14×14 | 1 | Caixote |
| `lenha` | 24×16 | 1 | Pilha de lenha |
| `ferramentas` | 18×18 | 1 | Machado no cepo e serrote |
| `entulho` | 16×16 | 1 | Monte de entulho (era das cinzas) |
| `pier` | 32×48 | 1 | Píer visto de cima (rente à água) |
| `horta_velha` | 48×32 | 1 | Horta abandonada |
| `horta_cuidada` | 48×32 | 1 | Horta cuidada (Reino Renascido) |
| `espantalho` | 18×30 | 1 | Espantalho |
| `canteiro_seco`, `canteiro_molhado` | 16×16 | 1 cada | Canteiro da horta do herdeiro |
| `planta_nabo`, `planta_trigo`, `planta_abobora` | 16×20 | 3 cada (crescendo) | As plantas da horta |
| `canteiro_flores_0`, `_1` | 24×16 | 2 tipos | Canteiros de flores (Reino Renascido) |
| `lampiao` | 10×26 | 1 | Lampião (Despertar) |
| `estandarte_0`, `_1`, `_2` | 12×34 | 3 cores | Estandartes (Reino Renascido; o brasão é desenhado por cima pelo jogo) |
| `estandarte_mastro` | 18×38 | 1 | Mastro |
| `cristal` | 12×22 | 1 | Cristal (Alta Fantasia) |
| `poste_cristal` | 12×30 | 1 | Poste de cristal (Alta Fantasia) |
| `pista_0`, `_1` | 14×12 | 2 | Fragmento da Queda no chão |
| `meteorito`, `meteorito_aberto` | 16×12 | 1 cada | Meteorito (evento) |
| `bandeirolas` | 48×22 | 1 | Festa: bandeirolas |
| `barraca_festa` | 32×32 | 1 | Festa: barraca |
| `mesa_banquete` | 32×22 | 1 | Festa: mesa |
| `lanterna_festa` | 10×24 | 1 | Festa: lanterna |

### Casas e obras

Cada obra tem um desenho por nível (`_n1` é o primeiro). A base da casa ocupa a parte de baixo do sprite; o resto é telhado e altura.

| Sprite | Tamanho | O que é |
|---|---|---|
| `barraco`, `barraco_bram`, `_edda`, `_maelis`, `_oswin`, `_tilda` | 48×44 | Casa de cada morador (ferreiro, taverneira, guardiã dos túmulos, velho guarda, camponesa) |
| `casa_n1` a `casa_n4` | 64×88 | Casa do herdeiro (n1 em ruínas) |
| `castelo_n1` a `castelo_n4`, `castelo_ruina` | 160×112 | Castelo |
| `muralha_ruina` | 16×12 | Muralha em ruínas (um trecho) |
| `muralha_n2` a `muralha_n4` | 16×26, 16×28, 16×32 | Trecho de muralha |
| `portao_quebrado`, `portao_n2` a `portao_n4` | 16×40 | Portão da muralha |
| `moradia_n1` a `_n3` | 48×60 | Moradia |
| `taverna_n1` a `_n3` | 80×88 | Taverna |
| `mercado_n1` a `_n3` | 80×72 | Mercado |
| `capela_n1` a `_n3` | 64×100 | Capela |
| `forja_n1` a `_n3` | 64×84 | Forja |
| `posto_n1` a `_n3` | 48×84 | Posto de guarda |
| `torre_n1` a `_n3` | 32×96 | Torre de vigia |
| `campo_n1` a `_n3` | 64×52 | Campo (plantação) |
| `guilda_n1`, `_n2` | 64×88 | Guilda |
| `guilda_n3` | 64×100 | Guilda (nível 3) |
| `galinheiro_n1`, `_n2` | 48×40 | Galinheiro |
| `curral_n1`, `_n2` | 64×52 | Curral |
| `memorial_n1` | 32×56 | Memorial |
| `jardim_n1` | 48×40 | Jardim |
| `estatua_n1` | 32×72 | Estátua |
| `farol_n1` a `_n3` | 48×28, 48×60, 48×122 | Farol da Linhagem, em etapas |
| `biblioteca_n1` a `_n3` | 80×46, 80×60, 80×76 | Grande Biblioteca, em etapas |
| `jardim_reis_n1` a `_n3` | 80×38, 80×46, 80×60 | Jardim dos Reis, em etapas |
| `obra_2x2`, `obra_3x2`, `obra_3x3`, `obra_4x3`, `obra_5x3` | 32×56, 48×56, 48×72, 64×72, 80×72 | Canteiro de obras (andaimes), pelo tamanho da obra |

### Gente e bichos (16×24)

Cada pessoa anda em 3 direções (`baixo`, `cima`, `lado`), com 4 quadros de caminhada cada. O quadro 0 é a pose parada.

| Sprites | Quadros | O que é |
|---|---|---|
| `heroi_baixo_N`, `heroi_cima_N`, `heroi_lado_N` | 4 cada | O herdeiro andando |
| `heroi_baixo_golpe_N`, `heroi_cima_golpe_N`, `heroi_lado_golpe_N` | 2 cada | Trabalhando: cortar árvore, quebrar pedra, construir |
| `heroi_baixo_espada_N`, `heroi_cima_espada_N`, `heroi_lado_espada_N` | 2 cada | Atacando com a espada |
| `npc_bram_*`, `npc_edda_*`, `npc_maelis_*`, `npc_oswin_*`, `npc_tilda_*`, `npc_corvin_*` | 4 por direção | Os 6 moradores com nome |
| `aldeao_0_*` a `aldeao_3_*` | 4 por direção | Os 4 aldeões |
| `aldeao_4_*` a `aldeao_7_*` | 4 por direção | As 4 aldeãs |
| `soldado_0`, `soldado_1` | 2 | O soldado (andando) |
| `galinha_0`, `_1` | 2 (12×11) | Galinha |
| `vaca_0`, `_1` | 2 (24×17) | Vaca |

## 4. Por onde começar

As peças que mais aparecem são as que mais mudam a cara do vilarejo:
1. os 6 chãos (principalmente grama, terra e calçada);
2. as árvores e os pinheiros (são centenas no mapa);
3. as casas dos 5 moradores, a casa do herdeiro e o castelo;
4. o herdeiro e os moradores.

Pode mandar aos poucos: cada PNG com o nome e o tamanho certos entra sozinho, e o resto continua com a arte de hoje.
