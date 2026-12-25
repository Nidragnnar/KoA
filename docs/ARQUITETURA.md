# Kingdom of Ashes — arquitetura técnica (registro de decisões)

Fonte de verdade: o documento "Arquitetura técnica em C++ — versão 1.0" do Nidragnnar.
Este arquivo registra **como** ele foi seguido e **onde** houve desvio, e por quê.

## Camadas

| Camada | Alvo CMake | Pasta | Depende de |
|---|---|---|---|
| Engine pura (testável sem janela) | `KingdomEngineCore` | `Engine/Core`, `World`, `Physics`, `Platform/FileSystem`, `Renderer/Animation`, `Renderer/ParticleSystem` | glm, EnTT, nlohmann/json |
| Engine de plataforma e render | `KingdomEngine` | `Engine/Core/Application`, `Platform`, `Renderer`, `Resources`, `UI`, `Debug` | SDL3, OpenGL 3.3 (glad), stb, Dear ImGui |
| Regras do jogo (sem janela) | `KingdomGame` | `Game/Inventory`, `Data`, `Kingdom`, `Buildings`, `Player`, `World`, `Exploration`, `Save` | KingdomEngineCore |
| Jogo (exe) | `KingdomOfAshes` | `Game/Main.cpp`, `App`, `Scenes`, `Render`, `UI`, `Demo` | tudo acima |
| Ferramenta | `AssetGen` | `Tools/AssetGen` | stb, json |
| Testes | `EngineTests`, `GameTests` | `Tests/` | GoogleTest |

## Decisões do documento, como implementadas

- **Game loop**: passo fixo de 60 Hz com acumulador (`ke::FixedTimestep`), render sincronizado com o monitor.
- **Resolução interna 640×360 unidades**, pixel-perfect, nearest-neighbor, escala inteira quando cabe (`calcularLetterbox`). Desde a 1.28 a tela interna tem **densidade 2** (1280×720 pixels): projeções, câmera, mapa e interface continuam em unidades, e a arte em 2x aparece com todo o detalhe.
- **Sprite batching**: `Renderer2D` junta até 16 384 quadriláteros por textura numa chamada.
- **Chunks de 32×32** no `TileMap`; o render só percorre os tiles visíveis.
- **ECS (EnTT)** só para objetos dinâmicos (árvores, rochas, baús, tochas, ruínas). Construções e definições são dados comuns, como o documento pede.
- **BuildingData** tem `id`, `name`, `level`, `unlocked`, `constructed`. Os custos vêm de `Data/Buildings/construcoes.json`.
- **Nível separado da aparência**: `spritesAparencia()` procura `casa_n{nível}_e{era}` e cai para `casa_n{nível}`. Para dar visual próprio a uma era, basta acrescentar o sprite ao atlas.
- **KingdomEra** (`DarkAge`, `Restoration`, `Prosperity`, `HighFantasy`) com `eraVisual` contínua: a troca leva cerca de 8 s por era, nunca de uma vez.
- **Saves** em `Saves/Save_001/{metadata,player,inventory,kingdom,world}.json`, com versão do formato, backup em `Save_001.bak` antes de sobrescrever, gravação atômica (.tmp → rename), validação (negativos viram 0, posição inválida volta ao início), queda para o backup se o principal estiver corrompido e um ponto de migração (`SaveSystem::migrar`). Só se salvam as **alterações** do mundo.
- **Dear ImGui** (F1): FPS, chamadas de desenho, colisões, inventário, forçar era, nível das construções, salvar/recarregar.

## Fase 4 — sistemas de vida

- **Relógio** (`Game/Kingdom/Clock`): das 6:00 às 2:00, 10 minutos a cada 7 s reais, semanas, 4 estações de 28 dias. Para em menus, painéis, conversas e no sono.
- **Dia e noite**: `ke::LightMap` (Engine/Renderer/Lighting) é um framebuffer que começa na cor ambiente e soma as luzes; o resultado multiplica a cena. Tochas, fogueira, janelas das casas reconstruídas e uma luz fraca no herói.
- **Moradores** como entidades EnTT com os componentes do documento: `Posicao`, `Movimento`, `Agenda` (rotina) e `Relacionamento`. Definições em `Data/NPCs/npcs.json`, falas em `Data/Dialogues/dialogos.json`, locais das rotinas em `Data/World/vilarejo.json`.
- **Rotina por horário** e caminho por **A\*** (`Engine/World/Pathfinding`) numa grade de bloqueio refeita quando um objeto some. **Simulação simplificada para quem está longe**: a mais de 380 px do herói, o morador anda em passos maiores, 4 vezes por segundo. Sem caminho possível, vai direto ao destino (para nunca travar).
- **Diálogos**: vale a primeira entrada cujas condições batem (primeiro encontro, já falou hoje, período, estação, nível da casa, amizade). Entradas `uma_vez` viram **memória** de acontecimentos e não se repetem. Amizade: +25 na primeira conversa do dia (100 = um coração, máximo 10).
- **Save v2**: o relógio vai no `world.json`, e há dois arquivos novos, `npcs.json` (conheceu, memória) e `relationships.json` (amizade). Um save v1 é migrado sozinho (`SaveSystem::migrar`).

Ainda não feito nesta fase: necessidades dos moradores, presentes (os gostos e desgostos já estão nos dados, mas faltam itens para dar) e chegada de moradores novos.

## Fase 5 — construção e reino

- **Construções** em `Data/Buildings/construcoes.json`: 8 tipos construíveis (moradia, campo, taverna, mercado, capela, forja, posto de guarda, torre), com 3 níveis, custos, `efeitos` por nível (`populacao_max`, `felicidade`, `seguranca`, `comida_dia`, `ouro_dia`...) e `limite`.
- **Colocação**: `World::podeConstruir` confere borda, água e muro, obstáculos, o herói e os locais das rotinas. A obra nasce com `constructed = false` (o campo do documento) e fica pronta na troca de dia. A prévia segue o herói (fica na frente dele).
- **Economia** (`Game/Economy`): `calcularResumo` soma os efeitos das construções prontas. `simularDia` roda em cada noite: impostos (1, 2 ou 3 ouro por morador), produção, consumo de comida (1 por morador), felicidade caminhando 40% rumo ao alvo, população que cresce (felicidade ≥ 50 e casa sobrando) ou vai embora (fome ou felicidade < 25).
- **Aldeões**: entidades com o componente `Aldeao`, tantas quanto `população − moradores com nome` (até 16). Passeiam entre locais e portas e somem à noite.
- **Eras**: desenvolvimento = soma dos níveis das construções prontas − 1. Limiares 8, 20 e 35.
- **Save v3**: `kingdom.json` guarda a lista de construções (com o tile das que o jogador colocou) e o estado do povo. Os saves v1 e v2 são migrados.

## Fase 6 — RPG e exploração

- **Regiões** (`Data/World/<id>.json` + `.txt`): vilarejo, Floresta Amaldiçoada e Cripta do Cavaleiro. Só a região ativa vive em `World::mapa` e `World::reg`; as outras ficam guardadas e são trocadas com `std::swap` (barato). As saídas são retângulos de tiles com destino e ponto de chegada. Cada região tem escuridão mínima e cor de penumbra próprias, que alimentam o mapa de luz. Os ids dos objetos fora do vilarejo levam o prefixo `regiao:`, para o save não confundir.
- **Inimigos** (`Data/Enemies/inimigos.json`, letra no mapa): componente `Inimigo` com vagar, perseguir (visão), recuo ao levar golpe, dano por contato com pausa, e a arrancada periódica do chefe. Renascem a cada manhã; o chefe derrotado não volta (marco `chefe_<id>`).
- **Combate**: J golpeia uma área na frente do herói, e cada golpe acerta cada inimigo uma vez só. Dano = ataque − defesa (mínimo 1). O herói tem 100 de vida, pisca invulnerável por 0,9 s depois de ser atingido e recua. H come 3 de comida e recupera 25 de vida. Derrotado, acorda em casa no dia seguinte (`World::reviver`).
- **Equipamento** (`Data/Items/equipamentos.json`): armas e armaduras com nível mínimo de forja e custo. É feito na porta da forja e equipado se for melhor que o atual.
- **Missões** (`Data/Quests/missoes.json`): o morador oferece a missão no fim da conversa (com requisito opcional). Objetivos de derrotar, construir, ter ou visitar, e recompensa na hora (recursos, item, amizade). Diário em L.
- **Save v4**: `player.json` ganha região, vida e equipamento; arquivo novo `quests.json` (missões, criaturas derrotadas, regiões visitadas, marcos). Os objetos de todas as regiões são salvos. Saves v1 a v3 são migrados.

## Fase 7 — progressão visual

- **Arte por era derivada da arte da era 1** (`Tools/AssetGen/Eras.cpp`): depois de importar a arte do NidraIA, cada sprite de terreno, vegetação, pedra, tocha e construção ganha versões `_e1`, `_e2` e `_e3`, recoloridas em HSV. Verdes mais vivos; nas construções o musgo some, os tons frios esquentam e as paredes clareiam; pedra embranquece; tochas viram chama azul na era 3; a grama ganha flores e as árvores florescem e brilham. Assim o estilo da arte importada acompanha a evolução. A forma das construções continua vindo do **nível** delas.
- **Transformação em onda** (`World::eraNoTile`): cada tile tem um atraso proporcional à distância da casa do herdeiro (com um pouco de acaso). Durante os ~8 s de transição de era, a mudança se espalha a partir da casa. Fora do vilarejo a terra segue amaldiçoada; a floresta só clareia (`cura_com_era`).
- **Troca de terreno e de objetos por era**: no Renascido, a lama vira calçamento; o poço vira fonte (`TrocaPorEra`); enfeites de `vilarejo.json` (`Enfeite`) aparecem quando a onda chega a eles: lampiões (era 2), estandartes (3), cristais de luz azul (4).
- **Atmosfera**: cinzas na era 1; vagalumes à noite a partir do Despertar; pétalas e borboletas no Renascido; poeira mágica e o dragão na Alta Fantasia.
- **Anúncio de era** (`EventoJogo::EraMudou`) uma vez por virada; os moradores ganham falas por era (`era_min` nos diálogos).
- **Áudio** (`Engine/Audio`): `Sintetizador` puro (testado sem placa de som) gera música generativa e efeitos, sem arquivos. Uma escala, andamento e instrumentação por era, mais uma trilha de perigo na floresta e na cripta. `AudioDevice` liga ao SDL3 (sem dispositivo, o jogo segue mudo). M liga e desliga o som. Os scripts de teste usam `SDL_AUDIODRIVER=dummy`.

## Fase 8 — finalização (versão 1.0)

- **Salvamento completo**: 3 espaços (`Save_001` a `Save_003`); o título mostra Continuar (o save mais recente pelo `metadata.json`), Novo Jogo e Carregar, com resumo de cada espaço (dia, era, horas jogadas, data) e confirmação antes de substituir. Objetos esgotados guardam o dia (`dia_esgotado`); a versão do save continua 4 (o campo novo é opcional).
- **Interface**: menu de Opções (volume da música e dos efeitos, tela cheia) gravado em `config.json`, ao lado da pasta Saves; tela de Controles; ambos no título e na pausa. Guia "Próximo passo" no HUD durante os primeiros dias (`World::proximoPasso`), até a primeira ida à floresta. Ícone da janela e do executável gerados pelo AssetGen (`Assets/UI/icone.png`, `Game/icone.ico`).
- **Balanceamento** (`Tools/Balanceamento`, resultado em `docs/BALANCEAMENTO.md`): um jogador automático joga 60 dias em ritmos diferentes. A simulação mostrou pedra como gargalo e ouro sobrando, então: árvores e rochas renascem (3 e 4 dias), o mercado vende lotes de pedra e madeira (mais barato a cada nível), o ouro diário da taverna e do mercado caiu, a horta rende menos, os limiares de era subiram para 8/22/40 e a Alta Fantasia exige o Cavaleiro Caído derrotado (`Kingdom::magiaLiberta`).
- **Otimização**: o `Application` registra no log, a cada 10 s, o FPS e o tempo de CPU por quadro (média e pior caso, sem a espera da sincronia vertical).
- **Testes**: 79 (renascimento, mercado, chefe e Alta Fantasia, guia), mais o roteiro ponta a ponta que agora passa pelo título com espaços de save.

## Fase 9 — Crônicas e memória do reino (versão 1.1)

O plano da 2.0 está em `docs/VISAO_2.0.md`.

- **Marcos e Crônicas** (`World::marcar`): todo acontecimento importante vira um marco único (`casa_reconstruida`, `construiu:taverna`, `missao:limpar_estrada`, `pista:...`, `titulo:...`). Se houver página em `Data/Lore/cronicas.json` (própria ou do grupo, `construiu:*`), ela entra em `World::cronicas` com dia e era. A cada marco os títulos são conferidos e os fragmentos do mapa são atualizados.
- **Lore** (`Game/Lore`): definições de títulos (requisitos combináveis: marcos, obras, tipos de obra, abates, população, era, fragmentos), fragmentos (região, tile, marco para aparecer, texto) e itens de loja; `preencher` troca `{nome}` e `{titulo}`.
- **Fragmentos no mapa**: componente `Pista`; `atualizarPistas` mantém na região ativa só os visíveis e ainda não lidos. Interação nova `TipoInteracao::Ler` e evento `LerPista`, que abre a leitura em papel.
- **Visitante**: um morador com `visita` em `npcs.json` só aparece depois do marco e a cada N dias; com `loja`, a conversa termina na banca (`World::comprar`). Não conta como morador na população.
- **Monumentos**: construções com `monumento` e `requer` (marco). A inscrição (`World::inscricao`) é montada com o estado real da campanha.
- **Save v5**: arquivo novo `chronicles.json`. Saves v1 a v4 são migrados, e as Crônicas são reconstruídas a partir do que já tinha acontecido (páginas sem data). Testado numa cópia do save real (v3).
- **Testes**: 92 (13 novos da fase 9) e o roteiro com as etapas 20 a 23 (Crônicas, leitura, mercador e carta, memorial).

## Fase 10 — estações e acontecimentos (versão 1.2)

- **Estações** (`Game/Kingdom/Estacoes.h`, `Data/World/estacoes.json`): o relógio passou a ter estações de 7 dias, para o ano inteiro caber numa partida. Cada estação traz um `ModificadorDia` (hortas, consumo, ouro das construções, felicidade) que `calcularResumo`/`simularDia` aplicam, mais força das criaturas e o intervalo do mercador.
- **Acontecimentos raros**: `World::eventoDoDia` sorteia pelo número do dia (hash), com requisitos de marco e era; por isso nada disso vai para o save. A Lua de Sangue tinge `luzAmbiente`; aurora, estrelas cadentes e fogos são desenhados na cena (os fogos e as estrelas numa camada de partículas própria, por cima da escuridão da noite). A estrela caída é um `Saqueavel` com `Meteorito`, recriada ao carregar enquanto não for recolhida (o marco `meteorito:<dia>` guarda isso).
- **Festival**: dia fixo no calendário; os moradores trocam a rotina por um lugar em volta da fogueira (`itemAtual = -2`), aldeões passeiam na praça, os `Enfeite` com `festival` só aparecem na hora da festa. Falas com condição `festival` e `evento`.
- **Balanceamento**: a simulação mostrou que um bônus de viajantes na primavera virava bola de neve (Renascido no dia 9 em vez de 18); ficou só +1 de ânimo, e o ritmo das eras voltou ao da fase 8.
- **Testes**: 103 (10 novos da fase 10) e o roteiro com as etapas 24 a 29 (festival de dia e de noite, as três noites raras, a estrela recolhida e o inverno).

## Fase 11 — regiões vivas (versão 1.3)

- **Regiões vivas** (`Game/World/Regioes.h`): regras puras e testáveis (`registrarAbate`, `noiteDaRegiao`, `fracaoCriaturas`, `producaoRegiao`) separadas do `World`. Só regiões com `vida` no JSON têm `EstadoRegiao` (corrupção, segurança, prosperidade, última visita). A noite das regiões roda em `World::dormir` antes do renascimento das criaturas, e só para regiões já visitadas. A produção vai para o relatório com a chave `recurso|região`.
- **Transformações**: lista no JSON da região. Vale a primeira cujo marco existe (`purificou:floresta`, `escolha:golem_cinzas:purificar`...). Ela troca nome, penumbra, hostilidade, era visual (`eraNoTile` fora do vilarejo), criaturas afastadas, piso de corrupção, efeito na felicidade (`World::modificadorReino`), chance da Lua de Sangue, rendimento dos veios, produção e enfeites próprios (componente `EnfeiteRegiao`, recriado em `atualizarEspeciais`). Como tudo deriva dos marcos, nada disso precisa de campo novo no save além do estado numérico.
- **Interações novas**: `TipoInteracao::Usar` (componente `Interativo`: o altar e o entulho) e `TipoInteracao::Decidir` (chefe rendido). Saídas podem exigir um marco (`requer`).
- **Chefe com escolha**: `InimigoDef::escolha` aponta para `Data/Lore/escolhas.json`. Com 30% da vida o chefe fica `rendido` (não anda, não fere, não morre) e a cena abre o painel de decisão. Esc adia; E perto dele reabre. `World::escolher` aplica recompensa, item, corrupção da região, os marcos `chefe_<tipo>` (não volta) e `escolha:<id>:<opção>`, e anuncia a transformação.
- **Save v6**: arquivo novo `regions.json`. Saves v1 a v5 são migrados: as regiões começam como no mapa e visitadas no dia carregado (sem abandono acumulado). Testado numa cópia do save real (v3).
- **Testes**: 119 (16 novos da fase 11) e o roteiro com as etapas 30 a 35 (painel R, o rito no Coração, a passagem, as minas, o veio, o golem que se rende, a escolha e as Minas Arcanas).

## Mouse (versão 1.3, depois da fase 11)

- **Engine**: `ke::Input` lê o mouse e converte a posição da janela para a tela interna (640×360), descontando as faixas pretas do letterbox e a densidade de pixels (`definirTela`, chamado pelo `Application` a cada quadro). Cliques e roda valem um passo de lógica, como as teclas. Com a janela de depuração (F1) sob o cursor, o jogo ignora o clique.
- **Jogo**: `Game/UI/Cliques.h` guarda as áreas clicáveis que cada painel registra ao ser desenhado; o passo seguinte consulta (`listaComMouse`: passar seleciona, clicar confirma; `cliqueFecha`: clicar fora ou no rodapé fecha). Assim o mouse usa exatamente o lugar onde a opção apareceu. O clique esquerdo fora dos menus ataca, virando o herói para o cursor.

## Fase 12 — Conselho Real e decisões (versão 1.4)

- **Conselho** (`Game/Kingdom/Conselho.h`): cargos, leis e casos vêm de `Data/Kingdom/conselho.json`. Regras puras (`fatorLealdade`, `efeitoNoCargo`, `lealdadeInicial`) separadas do `World`. O efeito de cada cargo entra em `World::modificadorReino`, junto com as leis; o `ModificadorDia` ganhou impostos, segurança, ouro por dia e madeira/pedra por dia, que `calcularResumo` aplica. O ouro da noite nunca deixa o cofre negativo.
- **Casos**: `World::noiteDoConselho` (em `dormir`) forma o conselho, mexe na lealdade conforme a felicidade e, a cada `dias_entre_decisoes`, traz um caso possível (requisitos de população, era, imposto, marco e lei; casos decididos só voltam se `repetir`). `World::decidir` aplica recursos (gasta até o que houver), felicidade, população, amizade, corrupção de região, lei, imposto e a lealdade de quem apoiou ou não aquela saída, e grava o marco `decisao:<caso>:<saída>`.
- **Save v7**: arquivo novo `council.json` (cargos, lealdade, leis, caso pendente, dia do último caso). Saves v1 a v6 começam sem conselho; ele se forma na manhã seguinte se o reino já tiver as obras.
- **Testes**: 131 (11 novos da fase 12 e 1 do mouse) e o roteiro com as etapas 36 a 38 (mouse na pausa e no ataque, nomear pelo G, o caso que abre depois do relatório e vira lei).

## Fase 13 — Defesa do reino (versão 1.5)

- **Regras** (`Game/Kingdom/Defesa.h`): `forcaHorda`, `composicaoHorda` (rodízio da criatura mais cara para a mais barata enquanto a força der) e `resolverSemHeroi` são puras e testadas sem mundo.
- **Muralha Leste**: uma construção fixa do mapa (`muralha`, 1×7 tiles) que o `World` trata à parte: não conta como obra nem como desenvolvimento no nível 1 (ruínas); de pé, `obstaculos()` tem só os trechos de muro, e o vão do portão (`caixaPortao`) é barreira apenas para a horda. O `WorldRenderer` desenha um trecho por fileira e o portão (inteiro ou quebrado).
- **Batalha**: começa em `World::passo` na hora marcada (`iniciarBatalha`). As criaturas da horda (`Inimigo::horda`) têm o seu próprio comportamento em `atualizarInimigos`: alvo vivo mais perto (herói ou `Soldado`), senão o portão ou a praça; só esbarram na muralha e no portão. Torres e soldados ficam em `atualizarDefesa`/`atualizarSoldados`. A derrota de uma criatura passou para `derrotarInimigo`, usado pela espada, pelas flechas e pelas lanças. O fim (`terminarBatalha`) dá o ouro, grava a página e marca a próxima horda; `resolverHordaSemHeroi` cobre o herdeiro longe, dormindo ou saindo no meio.
- **Save v8**: arquivo novo `defense.json` (dia da horda, número, próxima, vida do portão, notas para a manhã). A batalha em si não se salva: carregada depois das 20:00 do dia marcado, ela recomeça do portão.
- **Testes**: 143 (12 novos da fase 13) e o roteiro com as etapas 39 a 41 (reconstruir a paliçada pelo painel, o aviso dos batedores e a batalha com torre, soldados e o herdeiro).

## Fase 14 — Guilda, expedições e relíquias (versão 1.6)

- **Regras** (`Game/Kingdom/Guilda.h`): `poderAventureiro`, `desfechoPorMargem`, `chanceEmPalavras` e `sorteExpedicao` são puras. A sorte vem de um hash do destino e do dia da partida: o mesmo plano dá o mesmo resultado, e nada de sorteio vai para o save.
- **Guilda**: uma construção comum com `requer: estabilidade` (marco dado de manhã quando o reino está em paz). O nível dela diz quantos aventureiros recruta (`efeito aventureiros`) e quantas relíquias expõe (`efeito reliquias`).
- **Expedição**: `World::partir` valida e cobra a comida; `voltaDaExpedicao` (em `manhaDaGuilda`, chamada por `dormir`) calcula margem, ganhos, relíquia, feridos, sumiço e nível, e escreve no relatório da manhã.
- **Relíquias**: `efeitosReliquias()` soma as expostas (e as maldições não purificadas) e entra em `modificadorReino` (felicidade, ouro, segurança, comida), em `danoArma`/`defesaArmadura` e na chance da Lua de Sangue. Equipar automaticamente compara só o equipamento, sem o bônus das relíquias.
- **Painel da guilda** (abas Expedição, Aventureiros e Relíquias), com teclado e mouse; o menu de obras encolhe a linha quando há muitas obras.
- **Save v9**: arquivo novo `guild.json` (aventureiros, expedição em curso, relíquias). Saves v1 a v8 começam sem guilda.
- **Testes**: 155 (12 novos da fase 14) e o roteiro com as etapas 42 a 45 (construir e abrir a guilda, montar o grupo, a volta da expedição e a maldição revelada).

## Fase 15 — Vida cotidiana (versão 1.7)

- **Dados** (`Game/Kingdom/Cotidiano.h`, `Data/World/vida.json`): culturas, peixes, animais, receitas, presentes e o nome de cada item novo (o `nomeRecurso` procura neles). `sortearPeixe` e `textoPrato` são puras.
- **Horta**: `World::criarCanteiros` cria o solo (`Canteiro`, `Interativo "canteiro"`) e a planta (`PlantaCanteiro`) de cada canteiro; o estado fica em `World::canteiros` (cultura, dias crescidos, dia da rega, maduro). O crescimento acontece em `noiteDoCotidiano`, chamada por `dormir` com a estação de ontem. O `WorldRenderer` desenha a terra como chão (antes de tudo) e a planta na ordem de profundidade.
- **Pesca**: estado `pesca_` no `World` (não vai para o save). Durante a pesca o E e o clique só puxam a linha; o toque que encerra a pesca não fica guardado para relançar.
- **Animais**: `sincronizarAnimais` cria e remove as entidades `Animal` conforme os galinheiros/currais prontos (chave `<obra>#n`, onde fica o carinho do dia); `atualizarAnimais` faz o passeio em volta do terreiro.
- **Cozinha e pratos**: `cozinhar`, `comerPrato` (vida, felicidade e os bônus `buffDano`/`buffDefesa`, que somam em `danoArma`/`defesaArmadura` e zeram ao dormir). O painel do fogão é do `Hud` (botão "comer" no id 500).
- **Presentes**: `presenteParaDar` escolhe o favorito do morador (ou um prato) e `Conversa::presente` mostra a dica "F dar ..." no diálogo (clicável, id 600).
- **Save v10**: arquivo novo `life.json` (canteiros, bônus dos pratos, presente e carinho do dia). Saves v1 a v9 começam com a horta vazia e ganham 4 sementes de nabo.
- **Testes**: 171 (16 novos da fase 15) e o roteiro com as etapas 46 a 50 (horta, pesca com o clique, fogão e banquete, animais e carinho, presente ao Bram).

## Fase 16 — Castelo e brasão (versão 1.8)

- **Castelo**: a decoração `castelo_ruina` virou a construção fixa `castelo` (10×5 tiles, no mesmo lugar). Como a muralha, o nível 1 não conta como obra, nem no desenvolvimento, nem nos títulos. Construções fixas agora limpam o que estiver embaixo ao carregar o mapa.
- **Requisito por nível**: `NivelConstrucao::requer` (marco) e `requerTexto`. `World::requisitoProximoNivel` bloqueia o "Reconstruir" sem cobrar nada; o painel da construção mostra o motivo em vermelho.
- **Alas e brasão** (`Game/Kingdom/Castelo.h`): `DadosCastelo` (alas, peças, tinturas, lemas, brasão inicial), `textoBrasao` (a descrição heráldica), `girarPeca` (o editor) e `validar` (peças que sumiram dos dados voltam à inicial). No `World`: `alas`, `brasao`, `erguerAla`, `efeitosAlas` (entram em `modificadorReino`, em `soldadosDosPostos` e em `margemSemSorte`) e `definirBrasao`.
- **Desenho** (`Game/UI/Brasao.h`): o escudo e o pano são máscaras brancas por forma e divisão (`escudo_<forma>_<divisão>_a/_b`, `pano_<divisão>_a/_b`) tingidas com as cores do brasão; a borda e o símbolo (com contorno) vão por cima. O `WorldRenderer` desenha os estandartes da praça (enfeites `estandarte_*`) e as bandeiras do castelo como peças compostas na ordem de profundidade (`Desenhavel::desenho`). O castelo não passa de 112 px de altura porque fica no alto do mapa.
- **Save v11**: arquivo novo `castle.json` (alas, brasão, se o herdeiro já criou o dele). O nível do castelo vai no `kingdom.json` como o das outras construções. Saves v1 a v10 começam com o castelo em ruínas, sem alas e com o brasão dos reis antigos.
- **Testes**: 181 (10 novos da fase 16) e o roteiro com as etapas 51 a 53 (reconstruir pelo painel, alas pelo teclado e pelo clique, o editor do brasão com teclado e mouse, estandartes e bandeiras).

## Fase 17 — Fundações (versão 1.9)

- **World por assunto**: `Game/World/World.cpp` (núcleo: mapa, passo, interação, eras, a noite) e `World<Domínio>.cpp` para combate, moradores, save, crônicas, regiões, conselho, defesa, guilda, cotidiano e castelo. O que eles dividem (`LADO`, `baseTile`) está em `WorldInterno.h`. A lógica não mudou: só mudou de arquivo.
- **Save**: `SaveSystem::salvar` grava em `<slot>.novo` e troca com `<slot>` por renomeação (o anterior vira `<slot>.bak`); `carregar` termina uma troca interrompida. Os módulos opcionais e a versão em que apareceram estão numa tabela (`MODULOS`). Save v12: `semente` no `metadata.json` (`World::semear`; jogo novo sorteia, o roteiro e os testes seguem com 2026). A cena grava em segundo plano (`std::async`), uma gravação por vez, e espera a última ao fechar.
- **Saves-modelo**: `Tests/fixtures/saves/vNN/Save_001` (v1, v2, v3, v5 a v11, saves reais dos backups) e o teste `SavesModelo.TodasAsVersoesAbremEGravamNaAtual`.
- **Cena**: `enum class Painel` e `pilha_` em `WorldScene`; `abrir`/`fechar` (fechar limpa o conteúdo: id da construção, fragmento, banca, escolha, conversa). O relógio para com a pilha não vazia; o alvo some com a pilha não vazia ou durante a colocação de obra.
- **Mensagens**: os avisos vão para o canto de baixo à esquerda e para `Hud::historico()` (60 mais recentes, com estação, dia e hora); `N` abre o painel.
- **Regras nos dados**: `BuildingDef` ganhou `funcao`, `ruinas`, `contaComoObra`, `janelas`, `acoes` e `fumaca`; `World::funcaoDe`, `porFuncao`, `efeitoMaximo` e `efeitoTotal` respondem pelos dados (nível da forja = `nivel_forja`, dano das torres = soma de `dano_torre`...). `Kingdom::defsEmRuinas` vem dos dados. Um teste garante que nenhum `defId == "..."` volte ao código do jogo.
- **Colisão**: `World::obstaculos()` devolve um cache refeito quando a assinatura muda (colisores, região, obras e níveis) ou quando algo marca `sujarObstaculos()` (coleta, renascimento, noite, carregamento); `calcularObstaculos()` é o cálculo completo que os testes comparam.
- **Balanceamento**: `Tools/Balanceamento/JogadorAutomatico` (usado pela ferramenta e pelo teste `Balanceamento.RitmoMedioDentroDasFaixas`) e `alarmes()` com as faixas. Regras novas na `Economia`: capacidade do celeiro (`ModificadorDia::diasCeleiro`, 12 dias, +8 com o Celeiro Real) e 40% do excesso estragando por noite (`comida|estragou` no relatório); felicidade das obras com teto (`FELICIDADE_DAS_OBRAS`); aglomeração acima de 40 moradores.
- **Testes**: 191 (10 novos da fase 17) e o roteiro com a etapa 54 (mensagens e pilha de painéis).

## Fase 18 — Povo com nome e clima (versão 1.10)

- **Regras puras**: `Game/Kingdom/Povo.h` (`gerarHabitante`, `efeitosDoPovo`, `misturar` para sorteios fixos) e `Game/Kingdom/Clima.h` (`tempoDoDia`: o tempo vem do dia e da semente da partida, então não vai para o save).
- **No mundo** (`Game/World/WorldPovo.cpp`): `World::povo` (as pessoas), `ajustarPovo` (depois da economia da noite: chegadas em famílias de 2 a 4, desejos já cumpridos sorteados de novo; partidas escolhidas por quem mais esperou), `manhaDoPovo` (depois da horta crescer: a chuva rega, os desejos são conferidos, quem desiste vai embora), `desejoCumprido`, `tempoAqui` (céu limpo nas regiões com `"subterranea": true`). O `modificadorReino` soma o que o povo rende e o tempo do dia; `ModificadorDia::comidaDia` é a comida do povo.
- **Aldeões**: cada um na rua é uma pessoa (`Aldeao::habitante`, no máximo 16 andando); `TipoInteracao::Habitante` e o evento `AbrirFicha`. Painéis `Ficha` e `Povo` na pilha da cena.
- **Clima na tela**: chuva e neve desenhadas na tela por fórmula (sem estado), a tinta da cena multiplicada pela luz do tempo, a névoa do renderer somada à neblina, e raios na tempestade.
- **Eras**: `Kingdom::eraConquistada` (dos marcos `era:N`) impede a era de voltar atrás; o Reino Renascido pede 26 de desenvolvimento.
- **Save v13**: arquivo novo `people.json` (pessoas e o próximo id). Saves v1 a v12 ganham o povo ao carregar, do tamanho da população, pela sorte do save.
- **Testes**: 204 (13 novos da fase 18) e o roteiro com a etapa 55 (chuva com 46 pessoas a 120 quadros por segundo, ficha, lista do povo e neve).

## Fase 19 — Reputação, facções e intriga (versão 1.11)

- **Regras puras**: `Game/Kingdom/Faccoes.h` (`Reputacao` com três eixos, `FaccaoDef`, `TratadoDef` e `EfeitosTratado`, `ReacaoMarco`; `DadosFaccoes::reacaoA` soma todas as reações que casam com um marco, aceitando `*` no fim; `textoTratado`). Os dados vêm de `Data/Kingdom/faccoes.json`.
- **No mundo** (`Game/World/WorldFaccoes.cpp`): `relacoes`, `tratados`, `reputacao`, `desvios` e `suspeito` no `World`. `marcar()` chama `reagirAoMarco` depois de inserir um marco novo: é o único gancho dos acontecimentos, então nenhum sistema antigo precisou saber das facções. `noiteDasFaccoes` roda depois da noite do conselho (fama pelo imposto, deriva de 2% para o que cada povo gosta, emissários, sabotagem do Culto hostil, tratados que rendem ou caem, choque dos rivais) e termina em `noiteDaIntriga`.
- **Efeitos dos tratados** entram onde o jogo já somava bônus: `modificadorReino` (pedra, ouro, segurança, felicidade), soldados do portão e força da horda (`WorldDefesa`), força das expedições (`WorldGuilda`) e dano da arma (`WorldCombate`). O cristal por dia vai direto ao inventário na noite.
- **Missões de facção**: `MissaoDef::faccao` e `relacao` (sem `npc`); `aceitarMissaoFaccao` inicia pelo painel; `atualizarMissoes` sobe a relação ao cumprir.
- **Caso manual**: `DecisaoDef::manual` (o sorteio dos casos nunca escolhe; só a intriga abre `desvio`); `decidir` chama `resolverDesvio`.
- **Save v14**: arquivo novo `factions.json` (relações, tratados, reputação, desvios, suspeito). Saves v1 a v13 começam nas relações iniciais e refazem relações e fama pelos marcos que já têm (os tratados não, porque não existiam).
- **Interface**: `Painel::Vizinhos` na pilha da cena (tecla T); `Hud::acoesVizinhos` dá a ordem das linhas (tratados e missões de cada povo), a mesma do teclado e dos ids de clique.
- **Testes**: 213 (9 novos da fase 19) e o roteiro com a etapa 56 (T abre os vizinhos, E assina a Rota da Pedra, o clique aceita a missão da Ordem).

## Fase 20 — Mercado vivo, Livro do Reino e acessibilidade (versão 1.12)

- **Regras puras**: `Game/Kingdom/Mercado.h` (`BemDef`, `EncomendaDef`, `DadosMercado`, `EstadoMercado`; `precoUnitario`, `sorteDoDia`, `precoCompra`/`precoVenda` arredondando sempre a favor do mercado, `negociar` e `noiteDoMercado`). `lerMercado` recusa dados em que o impacto de um lote vença a taxa (o que daria lucro comprando e vendendo).
- **No mundo** (`Game/World/WorldMercado.cpp`): `World::mercado`, `bensNoMercado`, `podeNegociar` (o motivo vira a dica do painel), `comprarNoMercado`/`venderNoMercado`, `encomendar`, `tendencia`. `marcar()` chama `reagirMercado` junto de `reagirAoMarco`; `manhaDoMercado` (depois da virada do dia) recupera a pressão, grava o preço da manhã e entrega as encomendas na visita do Corvin. O mercado antigo (`precoLote`/`comprarLote`) saiu; a construção agora tem a ação `mercado`.
- **Alas**: `AlaDef::acao` (`AcaoAla` em `Castelo.h`), `World::podeAgirAla`/`agirAla`/`manhaDasAlas`; `guardaTreinada` entra em `soldadosDosPostos` e zera depois da horda.
- **Áudio**: `ke::Ambiente` e `Sintetizador::definirAmbiente`; os sons de fundo são vozes de efeito agendadas por lugar (o volume dos efeitos manda neles). `sonsDeAmbiente()` conta o que tocou, para os testes.
- **Entrada**: camada de ações no `ke::Input` (`mapear`, `pressionouAcao`, `segurandoAcao`, `ultimaPressionada`). `Game/UI/Teclas.h` lista as ações e as teclas padrão; `Contexto::aplicarOpcoes` aplica o `config.json`. A cena pergunta pela ação (as setas, Espaço e as teclas dentro dos painéis continuam fixas). A tecla do som (no `Application`) também segue a ação.
- **Livro do Reino**: `ABAS_LIVRO` na cena liga cada aba a um `Painel` e a uma ação; `abrirAba`, `abaAberta` e `entradaLivro` (Tab e o clique na faixa). O HUD desenha a faixa (`abasLivro`, ids 7100+) e o botão (id 7000).
- **Interface**: `Hud::areaDica`/`desenharDica` (a dica vai por cima de tudo), `definirEscalaTexto` (texto grande nas conversas, avisos e dicas), `marcaSimNao` (✓/✗ desenhados com pixels). `Opcoes` ganhou `teclas`, `textoGrande` e `velocidadeTexto`.
- **Save v15**: arquivo novo `market.json` (pressão, histórico, negócios do dia, encomendas, totais). As ações das alas foram para o `castle.json` (campos novos com padrão). Saves v1 a v14 começam com o mercado calmo.
- **Testes**: 224 (11 novos: 9 do mercado e das alas e 2 da engine, ambiência e teclas) e o roteiro com a etapa 57 (mercado pela tecla, compra e venda, abas pelo clique e pelo Tab, o botão do Livro, texto grande com dica e a troca de tecla nos Controles).

## Fase 21 — Linhagem (versão 1.13)

- **Regras puras**: `Game/Kingdom/Linhagem.h` (`TracoLinhagem`, `EfeitosTracos`, `ConjugeDef`, `DadosLinhagem`; `Membro` e `Linhagem` são o que vai para o save; `tracosDaMaioridade` sorteia pela semente da partida e pelo id do filho, sempre igual).
- **No mundo** (`Game/World/WorldLinhagem.cpp`): `World::linhagem`, `herdeiro()`, `efeitosHerdeiro()`, `podeCasar`/`casar`, `definirTutor`, `podeSuceder`/`passarCoroa`, `noiteDaLinhagem` (depois da virada do dia: nascimento, maioridade, velhice e a morte natural). O "herdeiro" deixou de ser fixo: o jogador é sempre o membro `linhagem.atual`, e `aplicarTracos` acerta a vida máxima. Os efeitos dos traços entram onde o jogo já somava bônus: `danoArma`, `modificadorReino` (felicidade e consumo), `margemSemSorte` (expedições), `taxaMercado` (nunca abaixo de 5%, para o mercado continuar sem lucro infinito) e a chance de descobrir um desvio.
- **Salto**: a sucessão soma 15 a `linhagem.anosSaltados` (o relógio do jogo não muda, para nada que depende do dia quebrar); `anoDoReino()` mostra o ano da história.
- **Crônicas**: `EntradaCronica::reinado`; o painel abre um cabeçalho a cada reinado depois da primeira sucessão.
- **Interface**: `Painel::Familia` (tecla Y e aba "Família" do Livro), `Hud::painelFamilia`/`acoesFamilia` (linhas `c:`, `t:`, `s:`). Passar a coroa pede o segundo E. Com um painel aberto, as dicas do HUD ficam por baixo dele.
- **Save v16**: arquivo novo `family.json`; páginas das Crônicas ganham `reinado`. Saves v1 a v15 viram a primeira geração (o fundador, Aren, Valente).
- **Testes**: 231 (7 novos: dados, herança, casamento, filhos e tutor, sucessão sem perder o reino, morte natural e save v16) e o roteiro com a etapa 58 (casar pelo painel, nascimento, maioridade com o tutor, sucessão com confirmação e as Crônicas por reinado).

## Mundo vivo (versão 1.14)

- **Regras puras**: `Game/Kingdom/MundoVivo.h` (`AldeiaDef`, `AjudaDef`, `ViajanteDef`, `DadosMundo`; `EstadoAldeia`, `PedidoAberto` e `EstadoMundo` vão para o save; `noiteDaAldeia`, `ajudaNecessaria`, `riscoCaravana`, `ordenarNoticias`). `sorteMundo` sorteia pela semente da partida, o dia e o assunto: a mesma partida tem sempre a mesma história.
- **No mundo** (`Game/World/WorldMundo.cpp`): `World::mundoVivo`, `noiteDoMundo` (depois da virada do dia, e só com a estrada leste limpa): a terra tomada avança, os pedidos vencem, as aldeias vivem (ou são abandonadas), pagam tributo, pedem ajuda, as caravanas passam (mexendo na pressão do mercado) e às vezes chega um viajante. As notícias da noite são ordenadas por importância; o relatório recebe só as `noticias_por_manha` primeiras. `atenderPedido` paga e aplica (prosperidade, gratidão, facção, fama, corrupção, soldados).
- **Interface**: o painel das Terras (`Hud::painelRegioes`, agora com seleção) mostra regiões, aldeias (a dica de cada uma vem com o mouse no nome), pedidos e notícias; `WorldScene::entradaRegioes` atende com E ou clique.
- **Save v17**: arquivo novo `villages.json` (aldeias, pedidos, notícias). Saves v1 a v16 começam com as aldeias como nos dados.
- **Testes**: 240 (9 novos: dados, evolução pela semente e pela corrupção, avanço da terra tomada, limite de notícias, ajuda e abandono, aldeia abandonada, caravanas, viajantes e save v17) e o roteiro com a etapa 59 (a notícia da fome na manhã e a ajuda pelas Terras).

## Guarda Real (versão 1.15)

- **Regras puras**: `Game/Kingdom/Guarda.h` (`TipoEsquadra`, `DadosGuarda`, `Esquadra`, `BonusGuarda`; `forcaEsquadra`, `soldoDaNoite`, `lutaNaRegiao`). `lerGuarda` não aceita mais de 3 esquadras.
- **No mundo** (`Game/World/WorldGuarda.cpp`): `World::esquadras`, `formarEsquadra`, `proximoPosto`/`definirPosto`, `treinarEsquadra`, `reforcarEsquadra`, `dispensarEsquadra`, `forcaNoPosto` e `noiteDaGuarda` (soldo ou deserção, efeito de cada posto, lutas com sorteio pela semente). Ganchos: `soldadosDosPostos` (reserva), `noiteDasRegioes` (região guardada não é abandonada), `noiteDoMundo` (escolta das caravanas, aldeia protegida; as notícias da Guarda entram no mesmo limite de 2), `margemSemSorte` (escolta das expedições).
- **Interface**: `Painel::Guarda` (tecla U e ação "guarda" do castelo), `Hud::painelGuarda`/`acoesGuarda`; dispensar pede o segundo E.
- **Save v18**: arquivo novo `guard.json`. Saves v1 a v17 começam sem esquadras.
- **Testes**: 247 (7 novos: força, formar e limite, a conta da luta, guardar a região, soldo e deserção, reserva e proteção da aldeia, save v18) e o roteiro com a etapa 60.

### Ordens pelo mapa das Terras (versão 1.34)

- **Dados**: `mundo.json` → `mapa` (`lugares`, na ordem de A/D; `rotas` das caravanas até Valdren; `trilhas`, só desenhadas). O fundo `Assets/UI/cenas/mapa_terras.png` (688×388 px) sai de `ferramentas\mapa_terras.ps1`, que monta o desenho com as artes do jogo a partir desses pontos: mudou um lugar ou uma rota, rode de novo.
- **No mundo**: `World::lugaresDoMapa` (só o que o herdeiro conhece), `ordensEm(lugar)` (pedidos e, para cada esquadra, o que ela pode fazer ali), `cumprirOrdem` (a ordem repetida chama de volta para a reserva) e `previsaoNoPosto` (a conta da luta mostrada na tela é a mesma da noite).
- **Posto novo `escolta:<aldeia>`**: a caravana dela corre o risco inteiro, mas a esquadra luta (`lutaNaRegiao`). Vencendo, a caravana chega, a aldeia ganha 3 de prosperidade e a região perde 3 de corrupção; chegando com escolta, o pedágio é × `escolta_pedagio`. A escolta geral (`escolta`) continua como na 1.15.
- **Socorro**: uma esquadra em `aldeia:<id>` resolve com luta, sem ouro, o pedido de criaturas ou bandidos que já estava aberto (`ajudarAldeia` é o mesmo efeito de pagar).
- **Save**: a versão não mudou (o posto é um texto em `guard.json`). Um posto que não existe volta para a reserva.
- **Roteiro**: `roteiro.ps1 -Release -Etapa 60` joga só uma etapa, em segundos, com as capturas em `build\etapa`.

## Combate com escolhas (versão 1.16)

- **Dados**: `InimigoDef` ganhou `comportamento` (`distancia`/`bando`), `tiro`, `aparencia`/`tinta`/`escala` (desenho emprestado e tingido) e `fase2`/`efeitoFase2`; `EquipDef` ganhou `efeito` (`queima`/`atravessa`). Seis criaturas novas nos mapas (letras V, N, O, J, Y, H).
- **Jogador**: `esquiva`, `recargaEsquiva`, `dirEsquiva`, `carga`, `carregado` (e `esquivando()`: a janela invulnerável). `EntradaMundo` ganhou `esquivar` e `atacarSegurando`; a ação `esquivar` (Shift) entrou nas teclas trocáveis.
- **Mundo** (`WorldCombate.cpp`): `golpearComEspada(carregado)`, `efeitoArma()`, a queimadura, a fase 2 dos chefes, o recuo e o tiro de quem fica longe, o chamado do bando (aplicado depois do laço) e dois componentes novos: `Projetil` (`atualizarProjeteis`) e `Brasa` (`atualizarBrasas`). `ferirHeroi` respeita a esquiva. As entidades que nascem durante o laço dos inimigos (tiros, brasas) só são criadas depois dele.
- **Desenho**: `Desenhavel` ganhou cor e escala (criaturas tingidas, herói translúcido na esquiva, brilho da carga); tiros e brasas com mistura aditiva.
- **Save**: não muda (o estado das lutas não é guardado).
- **Testes**: 252 (5 novos: a esquiva na janela certa, o golpe carregado em dobro, queimar e atravessar, à distância e em bando, as fases dos chefes na vida certa) e o roteiro com a etapa 61.

## Segundo e terceiro atos e regiões novas (versão 1.17)

- **Regiões**: `Data/World/pantano.json`/`.txt` e `torre.json`/`.txt`, carregadas pela lista `regioes` do vilarejo; as passagens usam `requer` (floresta → pântano com `misterio:primeiro_ato`, pântano → torre com `misterio:segundo_ato`). O pântano tem `vida` (corrupção, Terras, Guarda e o avanço da terra tomada).
- **Fragmentos**: `PistaDef` ganhou `ato` e `fonte`; `pistasDoAto`/`totalDoAto` fecham cada ato em `marcar()`. A fonte `biblioteca` não fica no mapa: `recuperarMemoria()` (ação Decifrar da Biblioteca Real, ou expedição bem-sucedida à Biblioteca Afundada).
- **Escolhas**: `OpcaoEscolha` ganhou `marco`, `perde` e `curaRegioes`; o final marca `final:<opção>` e, com ele, `misterio:terceiro_ato`. As facções reagem pelos marcos `escolha:...` (`faccoes.json`).
- **Chefes**: a Sacerdotisa e Varek usam o desenho de outras criaturas, tingido e ampliado (`aparencia`/`tinta`/`escala`).
- **Roteiro**: o modo roteiro ignora o mouse de verdade (`Input::ignorarMouseReal`), para a pessoa usando o computador não mudar o teste.
- **Testes**: 256 (4 novos: as passagens por ato, a sequência do mistério, os três finais e as regiões novas no save) e o roteiro com a etapa 62.

## A Quinta Era, Coroa Eterna (versão 1.18)

- **Dados**: `Game/Kingdom/CoroaEterna.h` (`FinalCoroa`, `DadosCoroa`, `lerCoroa`), lidos de `Data/Kingdom/coroa_eterna.json`.
- **No mundo**: `finalDaQueda()`, `coroaEterna()` (o marco `era:coroa_eterna`), `coroaAtual()` e `noiteDaCoroa` (a virada e o eco). Efeitos em `modificadorReino`; o eco em `forcaProximaHorda`. O `KingdomEra` não ganhou um quinto valor: a Coroa é um estado por cima da Alta Fantasia, e isso evitou mexer no pipeline de sprites `_eN`.
- **Tela e som**: a cena troca a cor da era pela da Coroa (no vilarejo), o HUD mostra "Coroa Eterna", o sintetizador ganhou o estilo 6 (era 4), e `Enfeite::marco` mostra o cristal vivo só depois de `coroa:cristal`. O epílogo usa o painel de leitura dos fragmentos (`leitura_ == "epilogo"`).
- **Save**: não muda (tudo vem dos marcos).
- **Testes**: 259 (3 novos: a virada pelo final e pela era, cada final com a sua Coroa, o eco nas hordas) e o roteiro com a etapa 63.

### O chamado do reinado (versão 1.36)

- **Dados**: `Game/Kingdom/Chamados.h` (regras puras: `DadosChamados`, `EstadoChamado`, `melhoresChamados`), lidos de `Data/Kingdom/chamados.json`. As quatro criaturas da brasa estão em `inimigos.json` (chefes com desenho emprestado e tingido) e as três grandes obras em `construcoes.json` (`requer: grande_obra:<id>`, marco dado ao aceitar o chamado).
- **No mundo** (`WorldChamado.cpp`): `chamadosOferecidos` (até dois), `aceitarChamado`, `objetivoDoChamado` (a linha do HUD), `cumprirChamado`. A brasa nasce em `renascerInimigos` enquanto `brasaAcesa(região)`; `forcaDoEco` substitui o valor fixo em `forcaProximaHorda`; `esperaDaObra` entra em `requisitoProximoNivel`; `unindoPovos` segura a relação e corta a rivalidade pela metade. `passarCoroa` chama `novoReinadoSemChamado`.
- **Tela**: `Painel::Chamado` abre sozinho uma vez por reinado (`EstadoChamado::oferecido`), quando nada mais está na tela, e pela caixa embaixo dos retratos da Família (`k:chamado`, sempre a última ação). As grandes obras só aparecem no menu depois do chamado e não ganham versão por era.
- **Save v19**: arquivo novo `calling.json`. Quem já estava na Coroa Eterna escolhe o primeiro chamado ao carregar.
- **Testes**: 308 (9 novos: a oferta, o lugar de cada brasa, o eco que se cala, as etapas, a obra herdada, a união, a paz, a sucessão, save v19), um save real v18 nas amostras e o roteiro com a etapa 64.

### O destino dos irmãos (versão 1.37)

- **Dados**: `DadosIrmaos` em `Game/Kingdom/Linhagem.h`, lido de `irmaos` no `linhagem.json`. O estado fica no próprio `Membro` (`destino`, `desde`, `proximo`, `ferido`, `magoa`) e em `Linhagem::disputa`. O destino é um texto só: `aldeia:<id>`, `esquadra:<id>`, `faccao:<id>`, `guilda` ou `exilio`.
- **No mundo** (`WorldIrmaos.cpp`): `irmaosDoReinado` diz quem conta (filhos do mesmo genitor de quem reina); `irmaoEm(destino)` só olha para eles, então o efeito acaba sozinho na sucessão. `destinosDe` monta a lista da tela com o motivo de cada recusa; `conferirDestinos` traz de volta quem perdeu o lugar; `noiteDosIrmaos` roda depois de `noiteDoMundo`. O comando entra em `BonusGuarda::comandante`, e o casamento segura a relação em `noiteDasFaccoes`.
- **Na sucessão**: `passarCoroa` escolhe quem contesta (`quemVaiContestar`) antes de trocar quem reina, faz crescer os irmãos pequenos (`crescer`) e dá a mágoa inicial. `opcoesDaDisputa` e `resolverDisputa` são as três saídas.
- **Tela**: na Família, os irmãos são linhas da própria árvore (`i:<id>`) e abrem `Painel::Irmao`; `Painel::Disputa` abre sozinho uma vez por dia até ter resposta (`d:<id>` na lista). Nos retratos, o manto verde é de quem reina ou reinou; os outros vestem azul ou vinho.
- **Save v20**: só campos novos no `family.json`; sem eles, os irmãos esperam um destino, sem mágoa.
- **Testes**: 318 (10 novos), um save real v19 nas amostras e o roteiro com a etapa 65.

### O fim da dinastia (versão 1.38)

- **Dados**: `Game/Kingdom/Dinastia.h` (`DadosDinastia`, `EstadoDinastia`, `Heranca`, `PaginaHistoria`), lidos de `Data/Kingdom/dinastia.json`.
- **No mundo** (`WorldDinastia.cpp`): `verificarDinastia` roda em `cumprirChamado`, em `noiteDoChamado` e ao carregar (um save que já tinha três chamados também fecha o livro) e dá o marco `dinastia:completa`, que zera `forcaDoEco` e tira a caçada dos chamados oferecidos. `historiaDaDinastia` monta as páginas na hora, a partir da linhagem, dos chamados e das Crônicas; nada dela vai para o save. O começo de cada reinado vem do dia da página `sucessao:<n>`.
- **A troca de partida**: `prepararHeranca` tira do mundo o que passa adiante; `WorldScene` recebe a `Heranca`, chama `fundarDinastia` num mundo recém-carregado e salva na hora. Antes disso a partida atual é salva, e o espaço escolhido, se ocupado, ganha uma cópia em `Saves/Arquivo/<espaço>_<nnn>` (`SaveSystem::arquivar`). Se salvar ou copiar falhar, nada é substituído.
- **A herança** é uma relíquia exposta que não conta em `reliquiasExpostas`. As relíquias da história (`nao_levar`) ficam.
- **Tela** (`Game/UI/HudDinastia.cpp`): `Painel::Dinastia` abre sozinho uma vez (marco `livro_da_familia`) e depois pela Família (`h:historia`); `Painel::Heranca` tem três passos. O resumo de um espaço (`Game/Save/ResumoSave.h`) é o mesmo do título.
- **Save v21**: `dinastia` no `family.json`; sem ela, é a primeira, sem herança.
- **Testes**: 328 (10 novos), um save v20 nas amostras e o roteiro com a etapa 66 (68 desde a 1.40). `roteiro.ps1 -Fora` roda com a janela fora da tela, sem tirar o foco de quem usa o computador; ali o desempenho só fica anotado, porque os quadros vêm limitados a uns 33 por segundo.

### Os povos em conflito (versão 1.39)

- **Dados**: `Game/Kingdom/Diplomacia.h` (`DadosDiplomacia`: presente, `ConflitoDef`, `MotivoVisita` e as opções; `EstadoDiplomacia` vai para o save), lidos de `Data/Kingdom/diplomacia.json`. `FaccaoDef` ganhou `artigo` e `lar` (para as frases concordarem), `requer` (o marco que faz o povo aparecer), `pede` e `oferta`.
- **No mundo** (`WorldDiplomacia.cpp`): `povoConhecido` filtra quem ainda não apareceu em toda a interface. `noiteDosConflitos` roda em `noiteDoMundo`, antes de recolher as esquadras: começa, move a balança (-100 a 100) e termina o conflito. `agirNoPovo` cumpre presente, suprimentos e mediação. Com o mundo vivo ativo, a nota antiga de rivais e o emissário por escrito ficam calados.
- **Pelo mapa**: os lugares `povo:<id>` de `mundo.json` e o posto de esquadra `guerra:<id>`; `OrdemMapa::acao` leva o que não é ordem de esquadra. O fundo é refeito por `ferramentas/mapa_terras.ps1`.
- **O emissário**: `manhaDaVisita` escolhe o povo e o motivo (o primeiro da lista que couber); a entidade `Emissario` anda da estrada leste até a praça e volta às 18h. `audiencia()` monta o texto e as opções na hora, e `responderAudiencia` aplica.
- **Telas** (`Game/UI/HudDiplomacia.cpp`): os Vizinhos mostram um povo de cada vez; `Painel::Audiencia` é a conversa na praça.
- **Save v22**: `diplomacia` no `factions.json`; sem ela, todos em paz e nenhuma visita marcada. Um povo que o save não conhecia nasce com as reações aos marcos que já aconteceram.
- **Testes**: 340 (12 novos), um save v21 nas amostras e o roteiro com a etapa 66 (o livro da família passou para a 67).

### A terra dos povos (versão 1.40)

- **Regiões como as outras**: `Data/World/terra_<povo>.json` e `.txt`, na lista `regioes` do vilarejo. `InfoRegiao` ganhou `era` (o visual do chão e das obras), `neve` e `terra` (`Game/World/Terras.h`: quem lidera, por onde o povo passeia, falas por humor, histórias e o lugar da bênção); `Saida` ganhou `minutos` (a estrada de volta). As casas e os objetos usam as mesmas listas `decoracoes` e `miudezas` do vilarejo, montadas por `World::montarObjetos`; `decoracoes` aceita `luz` e `luz_em`. Nada ali se colhe (`semColeta_`).
- **As regras** (`WorldVisitas.cpp`): `podeViajar` e `viajar` (a ordem `visitar` do mapa das Terras: só de Valdren, antes das 18h, sem horda no dia e com relação acima de -50), `audienciaDoLider` e `responderAoLider` (a mesma tela do emissário, que aqui continua até a despedida), `atualizarVizinhos` e `falarComVizinho` (o balão, desenhado por `Hud::baloes`) e `receberBencao` (relação 10, uma vez a cada 7 dias). Os números ficam em `terras`, no `diplomacia.json`.
- **Arte**: nada importado. `gerarTerrasDosPovos` (AssetGen) tira da arte que já existia o chão, os pinheiros e as pedras com neve (`norte_*`), a rocha da serra (`serra_terreno_5_*`) e a tenda do Culto. A altura do atlas agora cresce de 64 em 64 px, em vez de dobrar.
- **Save v23**: `conversas` e `bencaos` em `diplomacia` (factions.json); sem eles, nenhuma história ouvida nem bênção recebida.
- **Testes**: 353 (13 novos; um deles anda da chegada até cada lugar das cinco terras), um save v22 nas amostras e o roteiro com a etapa 67 (o livro da família passou para a 68).

## Desvios (e por quê)

| Documento | Feito | Motivo |
|---|---|---|
| vcpkg | CMake FetchContent com versões fixas | o vcpkg não está instalado; o FetchContent é o mesmo esquema que já funciona no Roguelike e não exige instalar nada |
| Box2D | não incluído | o documento diz "quando necessário"; a colisão AABB × tiles basta para o 0.1 |
| GoogleTest | GoogleTest v1.17.0 | igual |
| Movimento em 4 direções | sprites em 4 direções, mas com movimento diagonal | igual ao jogo de referência; a direção do sprite segue o eixo dominante. Fácil de travar em 4 se preferir |
| Era muda tiles, prédios, NPCs... | tiles, prédios, objetos e enfeites mudam por era (fase 7); os moradores ainda não | as versões por era vêm da recoloração da arte; os moradores usam sprites procedurais |
| Assets/ com sprites prontos | arte do NidraIA para terreno, vegetação e construções (`Assets/Arte`); herói, moradores e criaturas ainda procedurais | qualquer sprite pode ser trocado pondo um PNG do mesmo tamanho em `Assets/Arte`, sem mexer no código |

## Versões das bibliotecas

SDL 3.2.30 · glm 1.0.1 · EnTT 3.15.0 · nlohmann/json 3.12.0 · Dear ImGui 1.92.6 · GoogleTest 1.17.0 · stb (commit 4e9b368) · glad (OpenGL 3.3 core, no repositório)

## Chefes mais duros e a arte das criaturas novas (versão 1.19)

- **O problema**: cada golpe empurrava o chefe, e o recuo pulava a IA dele (inclusive o dano por encostar); golpeando sem parar, o chefe nunca revidava.
- **Dados**: `InimigoDef` ganhou `postura` (golpes que aguenta sem recuar; o carregado conta 2) e `golpe` (dano, raio, preparo e recarga do golpe em área). Os 4 chefes têm os dois em `inimigos.json`; as outras criaturas continuam recuando a cada golpe.
- **Mundo** (`WorldCombate.cpp`): `Inimigo` ganhou `golpesSofridos`, `preparo` e `recargaGolpe`. Perto do herói o chefe para e prepara o golpe (evento `ChefePrepara`); no fim acerta quem ficou no raio (`GolpeChefe`, respeitando a esquiva). Na fase 2 a recarga cai 35%. Quebrada a postura, ele cambaleia (`Cambaleou`).
- **Golpe forte**: com a carga cheia, sai sozinho (sem soltar), segurando o J ou o botão esquerdo do mouse; segurando o mouse parado, o herói mira o cursor. `Input::simularSegurarMouse` para o roteiro.
- **Desenho**: o círculo do golpe no chão enche até o golpe cair, e o chefe pisca. As 6 criaturas da 1.16 e os 2 chefes da 1.17 têm procedurais próprios (`criaturasDosAtos`, em `Sprites.cpp`) e a arte do NidraIA; o `aparencia`/`tinta`/`escala` ficou para quem quiser reaproveitar desenho.
- **Save**: não muda.
- **Testes**: 3 novos de chefe (postura, golpe em área avisado e o revide contra quem golpeia sem parar) e o do golpe carregado refeito; o roteiro testa o golpe forte pelo mouse (etapa 61) e captura o aviso de Varek (`113_chefe_golpe_area`).

## Arte própria do Pântano, da Torre do Selo e da Coroa Eterna (versão 1.20)

- **Estilo visual**: a região diz no JSON o prefixo da sua arte (`"estilo": "pantano"` no pântano, `"selo"` na Torre). No vilarejo, a Coroa Eterna usa o estilo `coroa`. `World::estiloVisual()` responde qual vale onde o herdeiro está.
- **Desenho** (`WorldRenderer::comEstilo` e `tilesDoEstilo`): para cada tile e objeto, `"<estilo>_<nome>"` entra no lugar de `"<nome>"` quando o atlas tem essa versão; senão fica a arte comum da era. O mapa, os ids e o save não mudam: é só desenho.
- **Sprites**: `estilos()` em `Sprites.cpp` faz os procedurais. Pântano: 5 chãos (musgo, turfa, margem, água parada e lajes afundadas), 3 salgueiros com barba-de-velho, juncos, pedras com limo e o toco podre. Torre: piso e paredes rúnicos, e tochas violeta (a luz delas vem de `"luz_tochas"` na região). Coroa: grama florida, terra clara, água limpa, mármore com filetes de ouro, muro branco e o cristal vivo das ruas (a lama vira calçada no Reino Renascido, então não tem versão). A cor de cada final continua vindo da grade da tela.
- **NidraIA**: todos com a arte final, menos as tochas violeta (procedurais, como as tochas comuns) e o `pantano_arbusto_0`, que é o junco 1 espelhado (duas sementes deram só um tufinho). Na Coroa, `saturacao` 0,7 a 0,8 e `ajusteBrilho` 1: sem isso a grama saía verde-limão e a calçada, branca demais. O atlas segue em 1024×2048 (agora com 753 sprites); a ideia de que estava cheio veio da conta das cópias por era, e estes sprites não têm cópias por era.
- **Save**: não muda.
- **Testes**: `Atos.EstiloVisualDasRegioes` (o estilo de cada lugar, as tochas violeta e nenhuma arte própria sem um sprite comum para substituir); o roteiro confere o estilo no pântano, na Torre e na Coroa e ganhou a captura `114_coroa_dia`.

## Valdren redesenhado, etapa 2: caminhos e bordas entre chãos (versão 1.21)

Plano completo e diagnóstico em `docs/VALDREN_VISUAL.md`.
- **Bordas entre chãos**: `gerarBordas` (em `Eras.cpp`, no AssetGen) recorta a variante 0 de cada chão que avança sobre outro (grama, terra, lama e calçada, em toda era e estilo) em 16 formas: 3 franjas irregulares por lado, que começam e terminam em 4 px para emendar com o tile vizinho, e 4 cantos. Logo depois da franja vem uma sombrinha. São 384 recortes de 16×16 (`<tile>_b<m>`), e o atlas continua em 1024×2048.
- **Desenho** (`WorldRenderer`): depois do chão de cada tile, cada vizinho de chão mais forte desenha o recorte por cima (grama > terra > lama > calçada > água; o muro não mistura). Os cantos só entram quando os dois lados vizinhos do canto não são do mesmo chão. A variante da franja sai do sorteio por tile. O chão e a era dos tiles à vista são calculados uma vez por quadro, com 1 tile de folga. Custo medido no roteiro: 100 quadros por segundo com bordas contra 102 sem.
- **Mapa** (`vilarejo.txt`), seguindo a referência: anel de terra em volta da praça, praça arredondada, eixo de terra do castelo até o lago, trilhas com curvas até cada casa, a horta, o cemitério, a forja velha e a borda da floresta, a estrada de lama ondulada até o portão leste, margem do lago recortada, lagoa oeste arredondada, floresta de borda irregular com clareiras (castelo, cemitério, a casa da Tilda), e sem os pedaços de muro soltos da praça. Os lugares das rotinas, as obras fixas, a horta, os fragmentos, a defesa e a saída ficaram onde estavam.
- **Saves**: o mapa não vai para o save. Ao carregar, objetos do mapa que ficarem embaixo de uma obra do jogador saem (`aplicar`), para saves de quem construiu onde agora há árvore.
- **Testes**: `Valdren.TudoSeAlcancaAPeAPartirDaPraca` (todo lugar das rotinas, horta, fragmentos, entrada das hordas, posto dos soldados, saída e chegada se alcançam a pé com o bloqueio dos moradores; no mapa antigo a casa da Tilda, duas casas da entrada das hordas e a saída estavam fechadas) e `Valdren.ObraAntigaTiraOQueOMapaNovoPosEmbaixo`. O `catalogo.ps1` desenha as bordas como o jogo.

## Valdren redesenhado, etapa 3: praça, castelo, casas e o píer (versão 1.22)

- **Casas dos moradores**: os 5 barracos iguais viraram a casa de cada um (`barraco_bram`, `_edda`, `_maelis`, `_oswin`, `_tilda`), com o ofício à mostra: a chaminé com brasa e a bigorna do ferreiro, os barris e a placa da taverneira, a vela e a pá da guardiã dos túmulos, o escudo e a lança do velho guarda, as ervas e os nabos da camponesa. Mesmo tamanho e base do barraco, então colisão e caminhos não mudam.
- **Praça e castelo**: banca do mercador com toldo listrado, dois bancos, o mural de avisos e uma carroça. Na entrada do castelo, dois braseiros acesos (animados, com luz). Os estandartes da era 2 andaram um tile para os lados, para dar lugar aos braseiros.
- **Quintais**: lenha, barris e caixotes junto das casas, como enfeites que não bloqueiam (ninguém fica preso neles).
- **Píer**: no fim da trilha sul, sobre o lago. Enfeites ganharam `chao` (rente ao chão, desenhado com o chão, a partir do canto do tile) e `anda` (tiles que ficam passáveis, mesmo sendo água). Na ponta do píer dá para pescar.
- **Enfeites**: também ganharam `animado` (`[base, quadros, fps]`), e `era: 0` vale desde o começo.
- **Arte**: NidraIA para as casas, a banca, o banco, o barril, o mural e o píer. O braseiro (animado), o caixote, a lenha e a carroça ficaram procedurais: no NidraIA, nesse tamanho, saíram disformes. Os de casas e móveis ganham versões por era como as outras construções.
- **Testes**: o teste de alcance ganhou a ponta do píer; o roteiro desce o píer andando e captura `10b_pier`.

## Valdren redesenhado, etapa 4: árvores variadas e a cena miúda (versão 1.23)

- **Árvores sorteadas por região**: o JSON da região pode ter `"arvores"` (lista com repetição = peso). O vilarejo mistura as três de sempre com dois pinheiros e uma árvore de outono; as outras regiões não têm a lista e seguem com as três de sempre (o Pântano troca as dele pelo estilo). Mesma madeira por árvore.
- **Miudezas**: lista `"miudezas"` no `vilarejo.json`, lida como os enfeites (todas da era 0): capim alto e cogumelos junto das árvores, flores no campo aberto, poças nas trilhas (rentes ao chão), 7 troncos caídos na borda da floresta, ferramentas perto da forja e a horta velha com o espantalho no campo leste. São 102 peças, geradas uma vez por um gerador que nunca as põe em lugar de morador, porta, horta, fragmento, defesa ou em cima de objeto do mapa. Não bloqueiam ninguém.
- **Embaixo de obra some**: `World::cobertoPorObra` diz se um ponto cai dentro de uma construção do vilarejo; o renderer monta as caixas das obras uma vez por quadro (`caixasDasObras`) e esconde o enfeite ali enquanto a obra existir. Assim o jogador constrói onde quiser sem capim atravessando a parede.
- **Arte**: tudo procedural nesta etapa. As receitas do NidraIA para os pinheiros, a árvore de outono, o tronco, a horta velha e o espantalho estão no `prompts.json`, mas a geração falhou por falta de memória (o computador estava com 3 GB livres); dá para gerar depois com `arte.ps1`. Capim, flores, cogumelos, poça e ferramentas ficam procedurais de propósito (pequenos demais para o NidraIA).
- **Testes**: `Valdren.ArvoresVariadasECenaQueNaoAtrapalha` (pelo menos 5 tipos de árvore no vilarejo, só as de sempre na floresta, nenhum enfeite em lugar de morador, e o enfeite embaixo de uma moradia nova some).
- **Desempenho**: medido com o Roblox aberto no computador, a checagem do roteiro deu 98 quadros por segundo sem as miudezas e 69 com elas; depois de montar as caixas das obras uma vez por quadro, 82. A medida variou muito entre rodadas, então o custo real ainda precisa ser medido com o computador livre.

## Valdren redesenhado, etapa 5: luz e atmosfera (versão 1.24)

- **Casas acesas com gente dentro**: cada casa de morador (as decorações com `"dono"` e `"janelas"` no `vilarejo.json`, em px a partir do canto do sprite) acende quando o dono está em casa acordado: a rotina dele está na casa e não é a hora de dormir (`World::casaAcesa`). O Bram, por exemplo, acende às 21:00, apaga às 22:00, acende ao acordar e fica escuro enquanto está na forja. Desenho como o das tochas: um halo quente e o vidro aceso na cena, e luz forte no mapa de luz (sem o halo, só o mapa de luz quase não aparecia).
- **Praça**: a banca do mercador ganhou uma lanterna (luz quente).
- **Névoa na borda da floresta**: pontos onde a floresta encontra o campo (blocos de 4×4 tiles com 2 a 10 árvores), refeitos só quando muda a região. Mais densa de madrugada (4h às 8h), média de noite e rala de dia; mais fraca conforme a era avança e mais forte com a neblina do clima. Vale em toda região que não seja subterrânea.
- **Tom frio nas ruínas**: o castelo em ruínas, a cabana do herdeiro e a muralha no nível 1 ficam num tom azulado.
- **Testes**: `Valdren.CasaAcendeComODonoEmCasaAcordado` (as 5 casas têm dono e janela; a do Bram acende às 21:30, apaga às 23:00, apaga às 10:00 e acende às 6:30); o roteiro verifica a janela do Bram às 21:30 e captura `12c_noite_janelas` e `12d_manha_nevoa`.
- **Desempenho**: com o Roblox aberto, a checagem do roteiro deu entre 78 e 88 quadros por segundo nesta etapa; não foi medido com o computador livre.

## Valdren redesenhado, etapa 6: moradores e animais no ambiente (versão 1.25)

- **Lugares novos das rotinas** (`locais` no `vilarejo.json`): `banco_praca` (na frente do banco), `horta_leste` (a horta velha), `pier` (na ponta do píer) e `mural`. As rotinas ganharam momentos neles: a Tilda capina a horta velha às 15:00, o Oswin pesca no píer às 15:00, a Edda descansa no banco às 17:00 e a Maelis lê os avisos às 18:30. As do Bram e do Corvin não mudaram. Os aldeões já passeiam entre todos os lugares, então os novos viraram destinos de passeio sem código novo.
- **Bichos soltos** (`animais_soltos`): 5 galinhas ciscando junto das casas da Tilda e da Edda desde o começo. Usam o mesmo `Animal` dos do galinheiro, com a chave `solto#n`: aparecem e somem pelo `sincronizarAnimais` e ficam fora da noite do cotidiano (não comem nem botam ovo). O carinho funciona, sem efeito.
- **Sentinelas do dia** (`vigias`): rondas de dois pontos (o portão leste e a frente do castelo). Com soldados nos postos (posto de guarda ou esquadra de reserva), uma sentinela por ronda vai e volta das 7h às 20h; somem à noite e quando os soldados de verdade estão em campo (a horda). São figurantes (`Sentinela`), separados do `Soldado`, para não mexer na defesa.
- **Desempenho**: o passo do mundo levou cerca de 1,5 ms tanto com as sentinelas quanto sem (medido num teste à parte, depois retirado). A checagem do roteiro, com o Roblox aberto no computador, deu entre 26 e 32 quadros por segundo nesta etapa (78 a 88 na etapa anterior, também com ele aberto); falta medir com o computador livre.
- **Testes**: `Valdren.BichosSoltosESentinelas`; o teste de alcance cobre os lugares novos (inclusive a ponta do píer); os testes de animais e o roteiro contam só os bichos do reino. O roteiro verifica o Oswin no píer e a Edda no banco e captura `11b_oswin_pier` e `11c_edda_banco`.

## Valdren redesenhado, etapa 7: os estágios das eras (versão 1.26)

Os quatro estágios do plano casam com as quatro eras que o jogo já tinha (a cor de cada sprite já muda por era; esta etapa troca o que está no chão).
- **Enfeites com era de sumir**: `"ate_era"` no `vilarejo.json` (o enfeite aparece da `era` até antes de `ate_era`). `World::enfeiteNaEra` junta a era, o festival e o marco numa regra só, usada pelo desenho, pelas luzes e pelos testes.
- **Era das cinzas** (o reino decadente): 5 montes de entulho e uma carroça tombada (somem no Despertar); os troncos caídos, as poças e a horta velha seguem até o Reino Renascido.
- **Despertar**: some o entulho da Queda; os lampiões (que já existiam) acendem.
- **Reino Renascido**: 4 canteiros de flores na praça e a horta cuidada no lugar da horta velha; os troncos e as poças vão embora; os estandartes (que já existiam).
- **Alta Fantasia**: 3 postes de cristal com luz azul na estrada leste, além dos cristais, da fonte e das tochas azuis de antes.
- **Sprites novos** (procedurais): `carroca_quebrada`, `canteiro_flores_0/1`, `horta_cuidada`, `poste_cristal`.
- **Testes**: `Valdren.EstagiosDasEras`; o roteiro verifica, nas capturas `29_era_1` a `29_era_3`, que o entulho foi embora, que os canteiros aparecem e que os postes de cristal acendem.

## Valdren redesenhado, etapa 8: a revisão final (versão 1.27)

- **Caminhos em todas as eras**: o teste de alcance (`Valdren.TudoSeAlcancaAPeAPartirDaPraca`) agora roda nas quatro eras; a fonte, os enfeites e as trocas por era não fecham caminho.
- **Saves antigos no mapa novo**: `Valdren.SavesAntigosNoMapaNovo` abre os 16 saves reais guardados nos testes (v1 a v17) no Valdren redesenhado: com as obras de cada um, todos os lugares se alcançam a pé e o herdeiro não acorda preso.
- **Proteção a mais**: ao carregar, se o herdeiro ficou dentro de algo sólido no vilarejo (uma árvore nova do mapa embaixo de onde ele salvou), volta para o ponto inicial.
- **Catálogo** (fora do Git): passou a apagar só as imagens que ele mesmo gera, e aceita `-Raiz` e `-Saida` para desenhar uma versão antiga tirada do Git (foi assim que saiu a comparação de antes e depois).

## Arte em 2x (versão 1.28)

- **Densidade**: `AppConfig::densidade` (2) multiplica o tamanho da tela interna (`RenderTarget::criar`), mas o letterbox continua calculado sobre a base de 640×360, então a escala inteira e o mouse não mudam. O mapa de luz fica em 640×360 e é esticado (a luz é suave de propósito).
- **Atlas**: cada região pode ter `"d": 2` no `atlas.json`. `ResourceManager::carregarAtlas` divide `w` e `h` por `d`, então `SpriteRegion::tamanho` é sempre em unidades do mundo e nenhum código de desenho, colisão ou posição precisou mudar. O atlas passou a 2048 px de largura.
- **AssetGen**: `importar` aceita o PNG com o tamanho do sprite (densidade 1) ou exatamente o dobro (densidade 2), guardada em `Img::densidade`. As eras (`recolorir`) copiam a densidade; as florzinhas das eras viram blocos d×d com a mesma chance por unidade; `gerarBordas` recorta em unidades.
- **Importação de pacotes** (`ferramentas/importar_arte.ps1` + `ImportarArte.cs`): corta a margem, reduz para o dobro do tamanho do sprite com a base no meio da borda de baixo, alfa duro e contorno de 1 px; personagens e animações usam a mesma área em todos os quadros; as 4 variantes de cada chão ficam com a mesma cor média.
- **Ficou de fora do pacote atual** (continua a arte anterior): casas, castelo, obras e objetos desenhados a 45° (banca, banco, baús, caixote, cercas, carroças, mural, píer, hortas, poço, fonte, lenha, túmulos), estandartes e as pistas (o pacote trouxe placas, o jogo usa um fragmento no chão).

## A arte refeita no Higgsfield (versão 1.29)

- **Pranchas:** cada imagem gerada traz vários desenhos com fundo transparente. `arte_fonte/higgsfield.json` diz qual sprite é cada desenho, fileira por fileira, e `ferramentas/importar_pranchas.ps1` (com `Pranchas.cs`) separa pelo alfa, reduz para o dobro do tamanho no mundo e grava em `Assets/Arte`. Os quadros de uma animação usam a mesma escala e são centrados pelo centro de massa, para o boneco não tremer.
- **Chão em blocos (`VARIANTES_CHAO` = 16):** a variante de um tile não é mais sorteada; ela vem da posição (`x % 4 + y % 4 * 4`), e as 16 formam um bloco contínuo de 4×4 tiles. Assim um tijolo ou uma pedra continua no tile vizinho. A água é um bloco de 2×2 tiles em 4 quadros, com a onda indo e voltando. `Tile::variante` continua no mapa, mas o chão não a usa.
- **Cor dos chãos:** cada textura é levada a uma cor média (`cor` no JSON) entre a do chão antigo e a da textura nova, para a mudança não clarear demais a era das cinzas.
- **Luzes das obras nos dados:** `luzes` em `Data/Buildings/construcoes.json` dá, por nível, os pontos do sprite que brilham à noite (janelas, a fornalha da forja, o cristal da torre). Substitui as posições fixas do código e o campo `janelas`. As bandeiras do castelo (`bandeirasCastelo`) foram realinhadas à arte nova.
- **Teste:** `Estilos.ChaosEmBlocoELuzesDentroDasObras` confere os 16 pedaços de cada chão em toda era e se as luzes caem dentro do sprite.
- **Continuam procedurais:** os brasões, panos e símbolos até a 1.30 (na 1.31 viraram máscaras importadas, que seguem recebendo as cores da linhagem), os estandartes e o mastro (o pano se encaixa neles por código), a luz e a sombra.

## Medir o desempenho (versão 1.29.1)

- **`KingdomOfAshes.exe --medir <segundos> --saves <cópia da pasta de saves>`** abre o primeiro save na praça às 10h, desliga a sincronia vertical, espera 2 s e escreve no `kingdom.log` (na pasta dos saves) quantos ms por quadro vão para a lógica, o desenho e a troca de tela. Para comparar versões, rode as duas alternadas, com o mesmo save: a carga do computador muda de uma hora para outra.
- **Medida de 22/12/2026** (o save do fim do roteiro, 3 rodadas alternadas de cada versão):

| Compilação | 1.28 | 1.29 |
|---|---|---|
| Release (o que vai no pacote) | 2131 a 2140 FPS | 2078 a 2150 FPS |
| Debug (sem otimização) | 79 a 80 FPS | 80 FPS |

- A arte da 1.29 não tem custo mensurável. As falhas da checagem de 100 FPS desde a 1.21 foram medidas em Debug, com outros programas abertos. A checagem do roteiro agora só cobra os 100 em Release (`roteiro.ps1 -Release`); em Debug o número fica anotado no relatório.
- **Dragão:** só cruza o céu onde há céu (`World::aCeuAberto`): não aparece em região `subterranea` nem `coberta` (a Torre do Selo).

## A interface nova (versão 1.30)

- **A cor da era só no mundo:** `RenderTarget::aplicarCor(grade, tempo)` aplica o ajuste de cor (saturação, brilho, vinheta) ao que já foi desenhado e troca de tela; o que vem depois sai com as cores próprias. A cena chama entre o clima e o HUD. Antes o ajuste valia para a tela toda, e na era das cinzas os painéis quase sumiam. Cena que não chama continua com o ajuste em `apresentar`.
- **Letra:** `BitmapFont` lê `Assets/UI/fonte.png` e `fonte.json` (célula, linha de base e largura de cada letra), gerados por `ferramentas/fonte.ps1` a partir da Jersey 10 (`arte_fonte/fontes/jersey10`, licença OFL, que vai junto no pacote). Na escala 1, um pixel da letra é um pixel da tela interna (meia unidade). Letra escura sai sem sombra.
- **Peças** (`Game/App/Contexto.h`): `desenharPainel` (tábua, friso de bronze e pregos), `desenharTecla` e `desenharRodape`, que transforma "W/S escolher   Esc fechar" em teclas desenhadas e devolve a área clicável de fechar. No `Hud`: `fita` (avisos, missões, horda) e `retrato`.
- **Painel aberto:** `Hud::definirPainel` esconde as fitas e a barra de teclas; só os avisos que nasceram depois de o painel abrir aparecem, por cima.
- **Obras em grade:** `Hud::COLUNAS_OBRAS` colunas; A/D anda uma obra e W/S uma fileira. O desenho é o sprite de nível 1 da obra. `efeitosDaObra` traduz os efeitos para a língua do jogador; os internos (`nivel_guilda`...) ficam de fora.
- **Retratos:** `Assets/UI/retratos/<id>.png`, 136×136 px (68×68 unidades), para os moradores, e `aldeao_0..7` para a ficha dos habitantes. Morador sem retrato usa o sprite ampliado.
- **Figura do habitante (1.30.1):** 0 a 3 são homens e 4 a 7 mulheres. `figuraDoNome` escolhe pelo nome (lista `femininos` do `povo.json`) mantendo a roupa sorteada, ao gerar a pessoa e ao carregar o save, então saves antigos se acertam sozinhos. Nome feminino novo entra em `nomes` e em `femininos`.

## Gestos dos personagens (versão 1.32)

- **Sem arte nova:** os quadros desenhados são os mesmos (4 passos por direção em gente, 2 por criatura; as criaturas ganharam quadros de luta na 1.33 e na 1.35). `Game/Render/Animacao.*` devolve uma `Pose` (deslocar, esticar, inclinar, girar, transparência) para cada um, e `Renderer2D::spriteCantos` desenha o sprite com os 4 cantos livres. São funções puras, testadas sem janela.
- **Os pés não saem do lugar:** a pose deforma em volta da base. Posição, colisão, alcance e dano não mudam.
- **Estado de desenho:** `Inimigo::ataque`, `mira`, `pancada` e `dor`, e `Soldado::ataque`. Quem fere chama `Inimigo::atacar(direção)`; o golpe em área passa `true`. Nada disso vai para o save.
- **Queda:** `derrotarInimigo` conta o abate na hora e deixa uma entidade `Caindo`, que tomba e some (1 s; chefe, 2,4 s). Ela não fere nem bloqueia. O herdeiro usa a mesma `poseQueda`, contada no renderer.
- **Quadros dos chefes (1.33):** `inimigo_<id>_arma`, `_golpe`, `_abalo`, `_joelhos` e `_caido`, numa tela de 48×52 unidades (a do passo é menor), com os pés no meio da base. `poseDesenhada` escolhe o quadro pelo estado da luta; sem o sprite no atlas, volta a pose por código. Virado para o herói, e não para `dir`. As pranchas `poses_*` entram pelo modo `poses` do `higgsfield.json`: o primeiro desenho é o chefe parado e só dá a escala.
- **Quadros das criaturas comuns (1.35):** `_passo`, `_arma`, `_golpe`, `_abalo` e `_caido`, numa tela de 28×28 unidades. A escolha é a mesma `poseDesenhada`; o `_abalo` vem da `dor`, e não da postura. No ataque corpo a corpo, o desenho vira para `mira` (o alvo pode ser um soldado). `_passo` entra no lugar do quadro 1 do andar; quem flutua desliza nele, sem alternar. No `higgsfield.json`, `nome!` espelha o desenho: todos os quadros olham para a direita.
- **Jeito de cada criatura:** campo `anima` do `inimigos.json`: `flutua`, `quatro` (patas), `pesado` ou nada (anda).
- **Moradores:** `poseAcao` liga a `acao` da rotina (`npcs.json`) a um gesto. Ação nova sem gesto só respira; para dar um, some o nome à lista de trabalho ou de conversa.
- **Tempo em lugar coberto:** `tempoAqui()` usa `aCeuAberto()`, então não chove nem neva em lugar `subterranea` ou `coberta`.

## Textos no feminino (versão 1.31.1)

- **Quem é mulher:** o povo, os filhos e quem reina, pelo nome (`femininos` do `povo.json`); moradores (`npcs.json`), cônjuges de fora (`linhagem.json`) e aventureiros (`guilda.json`), pelo campo `"feminino": true`. `World::mulher(membro)` responde para a família e `World::herdeira()` para quem reina.
- **Nomes curtos** (ofício, jeito, traço, título): o campo `nome_f` ao lado de `nome`; sem ele, vale o mesmo nome. No código, `nomeDe(mulher)` e `World::nomeTitulo()`.
- **Texto corrido:** `{o herdeiro|a herdeira}` escolhe a forma de quem reina (`concordar`, em `Game/Data/Genero.h`). Só vale nas páginas do `cronicas.json`, na `descricao` do `titulos.json`, nas falas do `dialogos.json` e no `texto` do `escolhas.json`; um teste acusa a marca em qualquer outro lugar, onde ela apareceria crua. Nos outros dados, prefira "quem reina".
- **Crônicas:** a página guarda o texto do dia em que foi escrita, então as de um reinado anterior não mudam quando a coroa passa.

## As ilustrações das telas (versão 1.31)

- **De onde vêm:** as mesmas pranchas do Higgsfield. `arte_fonte/cenas.json` diz o que há em cada uma, e `ferramentas/importar_cenas.ps1 -Origem <pasta>` (com `Cenas.cs`) recorta, reduz para o tamanho exato e grava com 256 cores, sem pontilhado (206 imagens, 9 MB).
- **Tamanhos** (px; na tela vale a metade): `Assets/UI/telas` 1280×720, `cenas` 480×270, `cenas/mini` 128×72, `retratos` 136×136, `retratos/mini` 72×72, `itens` 64×64 (relíquias) e 44×44 (equipamentos). Nada é ampliado: `Hud::cena` corta as beiradas quando o espaço é menor.
- **Nome = dado:** `decisao_<id>`, `escolha_<id>`, `pista_<id>`, `destino_<id>`, `evento_<id>`, `estacao_<id>`, `ala_<id>`, `regiao_<id>`, `aldeia_<id>`. Decisão ou fragmento novo só precisa do PNG com o nome certo; `Cenas.TudoQueOsDadosPedemTemImagem` acusa o que faltar.
- **Imagem que falta:** a tela continua funcionando sem ela, e o `ResourceManager` guarda a falta para não procurar o arquivo a cada quadro.
- **Relatório da manhã:** `RelatorioDia::cena` é decidida na virada do dia. O que vem depois vale mais: estação, noite rara, festival, batalha, nascimento, coroação e, por último, desmaio. Vazio = `manha`.
- **Cartões:** `EventoJogo::Tipo::Cartao` (alvo = cena, texto = título, recurso = legenda) mostra a ilustração no canto por 6 s, sem parar o jogo; com um painel aberto, espera ele fechar. Casamento, coroação, festival e noites raras usam.
- **Título:** `telas/era_N`, com N = era do save mais recente. Sem a imagem, volta o vilarejo à noite desenhado pelo motor.
- **Herdeira:** `World::herdeira()` olha o nome de quem reina na lista `femininos` e troca `heroi_*` por `heroina_*`.
