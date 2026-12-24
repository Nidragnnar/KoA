# Kingdom of Ashes: The Last Crown

![Tela de título: o castelo reconstruído sobre o vilarejo, à noite](docs/imagens/titulo.jpg)

Você é o último herdeiro de uma linhagem real e volta a um reino em ruínas. Corte lenha, reerga a sua casa, traga
gente de volta e descubra o que causou a Queda das Cinzas.

É uma mistura de **simulação de vida, gestão de reino e RPG de ação** em pixel art, para Windows. O jogo inteiro é em
português e roda numa engine própria, feita em C++20.

**Versão atual:** 1.38 ([o que mudou em cada versão](docs/HISTORICO.md))

## O mundo muda com o seu reino

O jogo começa em Dark Fantasy e, conforme você reconstrói, avança era a era até a Alta Fantasia. É o mesmo vilarejo:

![O mesmo vilarejo em quatro eras: Reino das Cinzas, O Despertar da Coroa, Reino Renascido e Reino da Alta Fantasia](docs/imagens/eras.jpg)

Existe uma quinta era, só para quem chega ao fim da história.

## O que dá para fazer

| ![O castelo real com as bandeiras da linhagem](docs/imagens/castelo.jpg) | ![A grade de obras do reino](docs/imagens/obras.jpg) |
|---|---|
| **Reconstruir.** Casas, hortas, muralha, monumentos e um castelo em quatro níveis, com as cores do brasão que você monta. | **Governar.** Impostos, comida, mercado com preços que mudam e um povo com nome, ofício e desejos. |
| ![O Golem de Cinzas nas minas](docs/imagens/combate.jpg) | ![O mapa das Terras do Reino](docs/imagens/terras.jpg) |
| **Lutar.** Espada, esquiva e golpe carregado contra criaturas e chefes na floresta, na cripta, nas minas e além. | **Cuidar das terras.** Aldeias vizinhas, caravanas na estrada e uma Guarda Real que recebe ordens pelo mapa. |
| ![Uma decisão do Conselho Real](docs/imagens/conselho.jpg) | ![O vilarejo à noite, com um dragão no céu](docs/imagens/noite.jpg) |
| **Decidir.** Um conselho com opiniões próprias, vizinhos que reagem ao que você faz e escolhas sem resposta certa. | **Viver.** Amizades, pesca, cozinha, animais, estações, festivais e noites raras. |

E o reino não acaba com você: o herdeiro casa, tem filhos e passa a coroa. Cada reinado tem o seu objetivo, e os
irmãos que não herdam o trono também querem um destino.

## Jogar

> [!NOTE]
> O pacote pronto para baixar ainda é o da **1.0**, bem mais simples que o das imagens acima. Para jogar a 1.38, por
> enquanto, é preciso [compilar](#compilar).

1. Baixe o `KingdomOfAshes-v1.0.zip` na [página da versão 1.0](https://github.com/Nidragnnar/KoA/releases/tag/v1.0).
2. Clique com o botão direito no zip e escolha **Extrair tudo**.
3. Abra a pasta e dê dois cliques em `KingdomOfAshes.exe`.

Não precisa instalar nada. Se aparecer "O Windows protegeu o computador", clique em **Mais informações** e depois em
**Executar assim mesmo**: o jogo é caseiro e não tem assinatura digital.

Os jogos salvos ficam em `%APPDATA%\Nidragnnar\KingdomOfAshes\Saves`. Há um guia mais detalhado em
[COMO_JOGAR.txt](docs/COMO_JOGAR.txt).

## Controles

O começo do jogo se joga com estas teclas, e a linha "Próximo passo", à esquerda da tela, diz o que fazer:

| Tecla | Ação |
|---|---|
| W A S D ou setas | andar |
| E ou Espaço | interagir: cortar, falar, construir (segure para continuar) |
| J ou clique esquerdo | atacar; segure para o golpe forte |
| Shift ou clique direito | esquivar |
| H | comer |
| B | obras |
| Tab | Livro do Reino, com todos os painéis em abas |
| Esc | menu: salvar, opções, controles e sair |

O mouse também funciona em todos os menus. Quase todas as teclas podem ser trocadas em **Opções → Controles**.

<details>
<summary>Todas as outras teclas</summary>

| Tecla | Ação |
|---|---|
| K | reino e impostos |
| V | mercado |
| R | terras, aldeias e pedidos de ajuda |
| G | Conselho Real |
| P | o povo |
| T | os vizinhos e a fama do herdeiro |
| Y | a família |
| U | a Guarda Real |
| L | diário |
| C | Crônicas do Reino |
| N | mensagens |
| F | dar presente na conversa; comer o prato no fogão |
| F5 | salvar |
| F11 | tela cheia |
| M | ligar e desligar o som |
| F1 | ferramentas de depuração |

</details>

## Compilar

Você precisa do Windows, do [Git](https://git-scm.com/) e do Visual Studio 2026 Community com a carga de trabalho de
C++. As bibliotecas são baixadas na primeira vez, então ela demora mais.

```powershell
git clone --depth 1 https://github.com/Nidragnnar/KoA.git
cd KoA
.\ferramentas\compilar.ps1 release
.\build\Game\Release\KingdomOfAshes.exe
```

Se o Windows não deixar rodar scripts, libere só para essa janela do PowerShell e tente de novo:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
```

O `--depth 1` baixa só a versão atual; sem ele, o histórico inteiro passa de 2 GB.

O `compilar.ps1` também monta a arte e roda os testes. As outras ferramentas:

| Comando | O que faz |
|---|---|
| `.\ferramentas\compilar.ps1 debug` | compila a versão de desenvolvimento |
| `.\ferramentas\roteiro.ps1 -Release` | o jogo se joga sozinho do começo ao fim, confere tudo e tira [capturas](capturas/roteiro) |
| `.\ferramentas\balanceamento.ps1` | simula a economia e grava o [resultado](docs/BALANCEAMENTO.md) |
| `.\ferramentas\empacotar.ps1 1.38` | monta o zip para os amigos e testa depois de extraído |

O roteiro e o teste do pacote usam saves próprios, então não tocam nos seus.

## Por dentro

A **Kingdom Engine** foi escrita para este jogo, com SDL3 e OpenGL 3.3. Quase todo o conteúdo fica fora do código, em
JSON, e os mapas são arquivos de texto com um caractere por tile, que dá para editar no Bloco de Notas.

| Pasta | O que tem |
|---|---|
| `Engine/` | a engine: janela, desenho, mundo, física, áudio e interface |
| `Game/` | as regras e as telas do jogo |
| `Data/` | obras, moradores, diálogos, missões, criaturas, história e mapas |
| `Assets/` | sprites, ilustrações, letra e shaders |
| `Tools/` | montagem da arte e jogador automático do balanceamento |
| `Tests/` | testes automáticos, com saves de versões antigas |
| `ferramentas/` | os scripts da tabela acima e os de importar arte |

Para ir mais fundo:

- [ARQUITETURA.md](docs/ARQUITETURA.md): como o código está organizado e por quê
- [VISAO_2.0.md](docs/VISAO_2.0.md): a identidade do jogo e o plano (revela a história)
- [VALDREN_VISUAL.md](docs/VALDREN_VISUAL.md): a reconstrução visual do vilarejo
- [GUIA_ARTE.md](docs/GUIA_ARTE.md): tamanhos, nomes e regras para desenhar sprites

## Créditos

- **Direção:** [Nidragnnar](https://github.com/Nidragnnar)
- **Arte:** gerada por IA (NidraIA e Higgsfield), recortada e ajustada para o jogo, mais desenhos feitos por código
- **Letra:** [Jersey 10](https://fonts.google.com/specimen/Jersey+10), sob a [licença OFL](Assets/UI/fonte_licenca_OFL.txt)
- **Bibliotecas:** [SDL3](https://github.com/libsdl-org/SDL), [EnTT](https://github.com/skypjack/entt),
  [GLM](https://github.com/g-truc/glm), [nlohmann/json](https://github.com/nlohmann/json),
  [Dear ImGui](https://github.com/ocornut/imgui), [stb](https://github.com/nothings/stb),
  [glad](https://github.com/Dav1dde/glad) e [GoogleTest](https://github.com/google/googletest)
