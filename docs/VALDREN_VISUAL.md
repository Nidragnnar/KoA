# Valdren: reconstrução visual do vilarejo

Plano do refinamento visual do mapa real de Valdren (tiles, sprites e objetos do jogo, nada de imagem estática).
Etapa 1 (este documento): diagnóstico do mapa atual e proposta das etapas seguintes, para validar antes de mexer.
Imagem de apoio: `capturas/catalogo/valdren_diagnostico.png` (os números abaixo são os do mapa).

## 0. O que a imagem de referência pede

A referência tem a mesma planta do Valdren atual: castelo ao norte, cemitério a nordeste, praça no centro e lago ao sul. Por isso a reforma muda o desenho do mapa, mas não a organização. O que ela traz de diferente:

- **Caminhos de terra** com curvas e larguras variadas, não de lama nem de pedra. Um anel de terra contorna a praça, e dele saem trilhas para cada casa.
- **Eixo norte-sul**: castelo, praça, lago. A estrada sul termina num **píer de madeira** sobre o lago, e há um segundo píer na cabana do pescador, a sudoeste. Isso resolve o problema 2.
- **Castelo**: duas torres, estandartes vermelhos, braseiros acesos na entrada, pátio cercado e postes com lanterna no caminho.
- **Praça**: pedra irregular em forma arredondada, com a **fonte no centro**. Em volta, barracas listradas, um mural de avisos, uma carroça, bancos, postes com bandeirola e canteiros.
- **Casas**: cada uma com quintal cercado, horta ou canteiro, lenha, barril e janelas acesas. São todas diferentes no telhado e no tamanho.
- **Cemitério**: cercado, com uma estátua de anjo, lápides em fileiras soltas e duas lanternas.
- **Leste**: horta grande com espantalho, celeiro com silo, curral com vacas e fardos de feno.
- **Oeste**: o poço a noroeste e uma horta ao lado das casas.
- **Lago**: margem irregular de pedras e capim, vitórias-régias.
- **Floresta**: borda irregular, pinheiros misturados com árvores de copa redonda e algumas de outono (vermelhas e laranja), e névoa nos cantos.

Sprites que faltam para chegar perto dela:
- píer de madeira (tiles), vitória-régia, pinheiro, árvores de outono;
- braseiro, poste com bandeirola, mural de avisos, carroça, banco;
- barril, caixas, lenha, feno, espantalho;
- estátua de anjo, celeiro com silo e cerca de madeira inteira (hoje só existe a quebrada).

A fonte, o poço, as barracas, as vacas, as hortas e as casas já existem em alguma era ou obra.

## 1. Como o vilarejo funciona hoje

| Ponto | O que existe |
|---|---|
| Estrutura | `Data/World/vilarejo.txt`: 64×40 tiles de 16 px, um caractere por tile. `vilarejo.json`: construções fixas (casa, castelo, muralha), decorações (os 5 barracos), enfeites por era, marco ou festival, e os `locais` das rotinas |
| Chão | 6 tipos (grama `.`, terra `,`, lama `=`, água `~`, calçada `:`, muro `#`), 4 variantes sorteadas por tile, 4 eras cada. **Não há tiles de transição**: cada tile é um quadrado inteiro de um só chão |
| Objetos do mapa | Árvore `T` (435), arbusto `B` (61), rocha `R` (27), cerca `f` (14), tocha `t` (11), túmulo `G` (8), baú `C` (6), poço `W`, fogueira `F`. Árvore e rocha são coletáveis; baú se abre |
| Tamanhos | Tile 16×16; árvore 32×48; barraco 48×40; casa até 96 px; castelo 160×112; a tela mostra 640×360 |
| Colisão | Muro e água são sólidos no tile. Árvore, rocha, tocha, cerca, túmulo, baú, poço e fogueira têm colisor pequeno na base. Os barracos têm colisor da base 3×2. Arbusto e enfeites não bloqueiam |
| Interação | Baús, fogueira da praça (cozinha), fragmentos da Queda, os moradores, as obras do reino |
| Saídas | Uma só: borda leste (tile 63, linhas 17 a 21) para a Floresta, ao lado do portão da muralha |
| Luz | Mapa de luz da noite; `Luz` em tochas, fogueira e enfeites; janelas acesas nas obras de nível 2 ou mais e no castelo; névoa rasteira que some com a era; neblina do clima; a cor da Coroa Eterna |
| Construções | `reino.construcoes`: as fixas e as do jogador, em qualquer lugar livre (sem obstáculo, fora dos `locais` e da horta). Sprite por nível e por era; a era chega a cada tile numa onda |
| Moradores | 6 com rotina por hora em `Data/NPCs/npcs.json` (casa, trabalho, poço, praça, fogueira), aldeões que passeiam, animais nos currais, soldados da Guarda. Andam por caminho calculado (A*) desviando de obstáculos |
| Save | Guarda as construções com tile, e só o estado dos objetos mexidos (árvore cortada, baú aberto), pelo id `arvore_<x>_<y>`. O mapa em si não vai para o save |

## 2. Problemas encontrados (números da imagem)

1. **Estrada leste-oeste reta**, com 2 tiles de largura, da borda oeste até a saída leste.
2. **Estrada sul reta**, que termina dentro do lago sem levar a nada.
3. **Lote da casa do herdeiro**: um retângulo de terra com bordas duras.
4. **Pátio do castelo**: outro retângulo de terra; a entrada não tem desenho de acesso.
5. **Praça**: um quadrado de calçada com o poço, a fogueira e 4 tochas iguais. Não tem bancos, barracas nem jardim (as barracas só aparecem no festival).
6. **Cemitério**: túmulos em grade e cercas em duas linhas retas; sem capela, monumento ou luz própria.
7. **Lago oeste**: um quadrado de água.
8. **Faixa de árvores** igual em todo o sul, e as bordas da floresta são paredes retas.
9. **Leste**: um campo de rochas espalhadas sem propósito.
10. **Pedaços de muro** soltos e simétricos em volta da praça.

Em todo o mapa:
- **A falta de bordas entre chãos**, que é a maior causa do ar quadriculado.
- **Os 5 barracos dos moradores são o mesmo sprite**, então nenhuma casa tem personalidade.
- **Faltam objetos de cena**: barris, caixas, lenha, carroça, bancos, mesas, troncos caídos, cogumelos, flores, capim alto, poças e ferramentas.

## 3. O que pode ser reaproveitado

- **Os 6 chãos e as 4 eras deles.** A onda de era por tile também já existe.
- **Os enfeites com `era`, `marco`, `festival` e `luz` no `vilarejo.json`.** Já mostram coisas conforme a era, o que serve de base para os 4 estágios da etapa 7.
- **A `TrocaPorEra`**, como o poço que vira fonte.
- **As `decoracoes`**, que já têm sprite, base e colisor.
- **Sprites que já existem**: lampião, estandartes, bandeirolas, barraca e mesa da festa, cristal, fonte, cerca, túmulo, tocha, canteiros, o jardim e o memorial.
- **A luz noturna**, as janelas acesas, a fumaça de chaminé, a névoa e o clima.
- **O AssetGen (procedural) com o NidraIA (arte final)**, para os sprites novos no mesmo estilo dos atuais.
- **O catálogo (`ferramentas/catalogo.ps1`)**, para comparar o antes e o depois de cada etapa.

## 4. Melhorias propostas, por etapa

| Etapa | O que muda | Novo no código? |
|---|---|---|
| 2. Caminhos e distribuição | Redesenhar o `vilarejo.txt` seguindo a referência: anel de terra em volta da praça, eixo castelo, praça e píer, trilhas com curvas e larguras variadas ligando castelo, praça, casas, cemitério, horta, forja, taverna e a saída leste. Lago e bordas da floresta irregulares, clareiras. **Bordas entre chãos**: o renderer desenha uma franja irregular do chão vizinho por cima do tile, com máscaras geradas no AssetGen | Sim: as bordas (renderer e AssetGen). O resto são dados |
| 3. Praça, castelo e casas | Praça de pedras irregulares com bancos, barracas fixas, postes, canteiros e o poço no centro. Castelo com caminho, muro quebrado, bandeiras e tochas. **Cada barraco vira uma casa diferente**, com quintal, cerca, lenha e depósito | Sprites novos (NidraIA). As decorações já aceitam qualquer sprite |
| 4. Vegetação e cena | Árvores variadas e mortas, troncos caídos, cogumelos, flores, capim alto, poças, barris, caixas, carroça, ferramentas perto das oficinas | Sprites novos e, talvez, um caractere novo no mapa para os enfeites miúdos |
| 5. Luz e atmosfera | Luz quente na praça e nas casas habitadas, janelas dos barracos acesas à noite, névoa mais densa nas bordas da floresta, sombra fria nas ruínas | Pequeno: janelas e luz nas decorações |
| 6. Moradores e animais | Lugares novos para as rotinas (bancos da praça, horta, oficinas) e soldados de vigia no portão e no castelo | Dados (`npcs.json`, `locais`); a patrulha pode pedir código |
| 7. Estágios de evolução | Os 4 estágios pedidos casam com as 4 eras que o jogo já tem. Entulho, carroça quebrada e cerca caída somem com a era; jardins, postes e cristais aparecem | Um campo novo, `ate_era` (o enfeite some a partir de tal era), e a troca por era para mais objetos |
| 8. Testes | Colisão, caminho de todos os moradores, espaço para construir, desempenho e saves antigos | Testes novos |

## 5. Arquivos que vão mudar

- `Data/World/vilarejo.txt` e `vilarejo.json`: mapa, decorações, enfeites e `locais`.
- `Data/NPCs/npcs.json`: rotinas com os lugares novos (etapa 6).
- `Tools/AssetGen/Sprites.cpp`, `arte_fonte/prompts.json` e `Assets/Arte/*.png`: sprites novos e as máscaras de borda.
- `Game/Render/WorldRenderer.cpp/.h`: bordas entre chãos, janelas e luz das decorações.
- `Game/World/World.cpp` e `WorldSave.cpp`: o campo `ate_era`, e limpar objetos que fiquem sob obras antigas na carga.
- `Game/Demo/Roteiro.cpp` e `Tests/GameTests/*`: os pontos fixos que mudarem, e os testes novos.
- `docs/ARQUITETURA.md`, `README.md` e este documento.

## 6. Riscos técnicos

- **Saves de outros jogadores.** O seu Save_001 só tem a casa e a muralha, mas quem já construiu pelo vilarejo pode ter uma obra exatamente onde o mapa novo põe uma árvore ou um barril. Proposta: ao carregar, apagar objetos do mapa que fiquem embaixo de uma construção, como já se faz com as obras fixas.
- **Ids por posição.** Uma árvore que mudar de lugar ganha outro id. Um save antigo com ela cortada a vê de pé de novo; é inofensivo, mas acontece.
- **Espaço para construir.** O vilarejo é onde o jogador constrói. Muito enfeite sólido tira lugar das obras. Proposta: os enfeites miúdos não bloqueiam, ou somem sozinhos quando uma obra é posta em cima.
- **Caminhos dos moradores.** O A* desvia de obstáculos, mas um enfeite sólido mal posto pode fechar uma passagem. Proposta: um teste que manda cada morador a cada lugar da rotina dele.
- **Testes e roteiro com coordenadas fixas** (a praça, o poço, as obras do roteiro): vão precisar de ajuste a cada mudança do mapa.
- **Desempenho.** Mais objetos aumentam a ordenação por profundidade; só o que a câmera vê entra, mas a checagem de 100 FPS do roteiro precisa continuar passando.
- **Atlas.** Há uns 650 px de altura livres em 1024×2048. Se passar disso, ele dobra sozinho para 1024×4096 (funciona, mas usa mais memória de vídeo).
- **Consistência da arte.** Os sprites novos saem do NidraIA com a mesma receita dos atuais. Algumas sementes falham, como o junco da 1.20, e é preciso olhar cada um.

## 7. Ordem de trabalho

Uma etapa por vez, nesta ordem, cada uma com capturas de antes e depois pelo catálogo e com o roteiro passando. Só passo para a seguinte com o seu ok.

## 8. Referência de personagens (para uma etapa própria, depois do mapa)

O usuário mandou uma folha de personagens no mesmo estilo: proporção mais "chibi" (cabeça grande), contorno escuro e roupas com cor por ofício.

| Na folha | O que o jogo tem hoje | O que seria novo |
|---|---|---|
| Herói em 4 direções, corrida, ataque com rastro e habilidade com aura | Herói em 3 direções (o lado espelhado), 4 quadros de andar e 2 de golpe | Quadros de corrida e de habilidade, rastro do golpe |
| Aldeões camponeses, artesãos e nobres | 4 aldeões, sem ofício visível | Variedade por ofício e por classe |
| Comerciantes, sacerdotes, ferreiros, caçadores e mago | Os 6 moradores com nome (Bram é ferreiro, Maelis é a maga...) | Figurantes de cada ofício, para os prédios terem quem trabalha neles |
| Soldados e guardas | Um sprite de soldado (Guarda Real) | Lanceiros e guardas em versões distintas |
| Animais: galinhas, vacas e cavalo | Galinha e vaca | Cavalo |
| NPCs especiais (anciões, rei e rainha) | Ninguém | Figuras da história (o conselho, a linhagem) |

Tamanho: os personagens do jogo têm 16×24 px; a folha sugere o mesmo tamanho, então a troca não mexe em colisão nem em posição.

## Andamento

- **Etapa 1** (diagnóstico): feita.
- **Etapa 2** (caminhos e bordas entre chãos): feita na versão 1.21; detalhes em `docs/ARQUITETURA.md`. Comparação em `capturas/catalogo/valdren_etapa2_antes_depois.png`. Ficou para as etapas seguintes: o píer (o caminho do sul já chega na margem), a fonte no centro da praça (hoje o poço vira fonte na era 2) e os sprites novos.
- **Etapa 3** (praça, castelo, casas e píer): feita na versão 1.22; detalhes em `docs/ARQUITETURA.md`. A fonte no centro da praça continua sendo o poço, que vira fonte na era 2 (mudá-lo de lugar mexeria no fragmento do poço).
- **Etapa 4** (vegetação e cena): feita na versão 1.23; detalhes em `docs/ARQUITETURA.md`. Pendente: a arte do NidraIA dos pinheiros, da árvore de outono, do tronco, da horta velha e do espantalho (faltou memória; hoje estão procedurais).
- **Etapa 5** (luz e atmosfera): feita na versão 1.24; detalhes em `docs/ARQUITETURA.md`.
- **Etapa 6** (moradores e animais): feita na versão 1.25; detalhes em `docs/ARQUITETURA.md`.
- **Etapa 7** (estágios das eras): feita na versão 1.26; detalhes em `docs/ARQUITETURA.md`.
- **Etapa 8** (revisão final): feita na versão 1.27. Caminhos conferidos nas quatro eras e com os 16 saves reais de versões antigas; o herdeiro não acorda preso. Desempenho: só foi medido com outros jogos abertos no computador (veja `docs/ARQUITETURA.md`); falta uma medida com o computador livre.

Com a etapa 8, o plano de Valdren está completo. Ficaram para depois: a arte do NidraIA de algumas peças (hoje procedurais), a medida de desempenho com o computador livre e a folha de personagens (seção 8).
