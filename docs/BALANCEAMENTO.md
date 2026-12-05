# Balanceamento (simulação)

Gerado por `ferramentas\balanceamento.ps1`: um jogador automático (`Tools\Balanceamento\JogadorAutomatico`)
joga 120 dias com a lógica real do jogo. Toda manhã ele coleta N árvores, rochas ou baús (o mais perto do que falta),
cuida da horta (e compra sementes do Corvin), nomeia o conselho e segue a maioria nos casos, repara o portão,
compra pedra no mercado com o ouro que sobra, constrói e melhora por prioridade (castelo incluído), ergue alas,
manda expedições com dois aventureiros, usa imposto baixo quando o povo está abaixo de 50 de felicidade, e dorme.
As hordas são resolvidas pelas defesas, sem o herdeiro.

**Fase 17 (regras novas):** o celeiro guarda 12 dias de consumo (+8 com o Celeiro Real) e 40% do que passar disso
estraga por noite; a felicidade que as obras dão se aproxima de um teto de 35 (cada obra a mais rende menos); acima
de 40 moradores, cada um tira 0,5 de felicidade (aglomeração).

**Faixas (viram alarme):** nenhum recurso negativo; do dia 10 em diante, entre 1 e 20 dias de comida guardados;
felicidade a partir do dia 20 acima de 40; no ritmo de 25 coletas, Reino Renascido entre os dias 10 e 22.
O ouro ainda acumula no fim do jogo (sem destino): fica para o mercado vivo e a Guarda Real.

**Fase 18:** o povo com nome rende pelas profissões (madeira, pedra, comida, ouro, segurança) e cada desejo realizado
alegra um pouco o reino; o tempo do dia (chuva rega a horta, neve deixa todos mais lentos, neblina reforça a horda)
vale na simulação. O limiar do Reino Renascido subiu de 22 para 26 de desenvolvimento (a era já alcançada não volta
atrás). O jogador automático constrói hortas também quando a reserva fica abaixo de 2 dias.

**Suposições (estimativas, não medidas de gente jogando):** cada coleta leva uns 10 s de jogo
(andar + golpes), então 12/25/40 coletas por dia ≈ 2/4/7 minutos de coleta num dia de 14 minutos.
O jogador automático não luta: a derrota do Cavaleiro Caído é marcada num dia fixo.
As estações (7 dias cada) valem na simulação. O jogador automático constrói muitas hortas, então o
inverno quase não o afeta; quem tem poucas hortas sente a comida cair (ex.: 1 horta e 15 moradores = -13 por dia).

### Coletas por dia: 12 | Chefe derrotado no dia: 30 | Dias simulados: 120

- O Despertar da Coroa: dia 6
- Reino Renascido: dia 16
- Reino da Alta Fantasia: dia 30
- Desejos realizados: 40 (dia 60: 30); desistiram de esperar: 12
- Vizinhos no fim: anões +100, Ordem +45, Culto -36; tratados em vigor: 2; fama: justiça +74, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 49 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 228 de ouro de soldo em 120 dias
- Mercado: 3800 de comida vendida; 1861 de ouro em vendas e 15563 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 1 | 8 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 4 | 8/15 | 45 | 14 | 5 | 6 | 19 (2.4) | 0 | 4 | 1/0 | 0 | 0/0 |
| 3 | 0 | 5 | 8/15 | 49 | 12 | 9 | 9 | 21 (2.6) | 0 | 5 | 1/0 | 0 | 0/0 |
| 5 | 0 | 7 | 10/15 | 51 | 24 | 18 | 9 | 26 (2.6) | 0 | 7 | 1/0 | 0 | 0/0 |
| 10 | 1 | 18 | 16/27 | 56 | 93 | 7 | 14 | 107 (6.7) | 0 | 18 | 1/0 | 0 | 0/0 |
| 20 | 2 | 30 | 23/39 | 62 | 132 | 12 | 29 | 263 (11.4) | 4 | 30 | 1/0 | 0 | 1/5 |
| 30 | 3 | 45 | 31/47 | 68 | 153 | 80 | 17 | 238 (7.7) | 0 | 45 | 1/0 | 5 | 2/12 |
| 40 | 3 | 58 | 41/59 | 69 | 266 | 108 | 20 | 512 (12.5) | 26 | 58 | 1/0 | 10 | 2/12 |
| 50 | 3 | 65 | 51/60 | 73 | 190 | 232 | 64 | 622 (12.2) | 21 | 65 | 1/0 | 15 | 3/14 |
| 60 | 3 | 96 | 61/108 | 67 | 203 | 76 | 135 | 800 (13.1) | 59 | 96 | 2/1 | 20 | 4/14 |
| 70 | 3 | 102 | 71/132 | 62 | 326 | 453 | 526 | 973 (13.7) | 97 | 102 | 2/1 | 25 | 4/14 |
| 80 | 3 | 102 | 81/132 | 53 | 333 | 925 | 1157 | 928 (11.5) | 0 | 102 | 2/1 | 30 | 5/14 |
| 90 | 3 | 103 | 87/132 | 50 | 327 | 1384 | 1740 | 1106 (12.7) | 41 | 103 | 2/1 | 35 | 6/14 |
| 100 | 3 | 106 | 95/132 | 51 | 262 | 1754 | 2140 | 1310 (13.8) | 129 | 106 | 2/1 | 40 | 7/14 |
| 110 | 3 | 125 | 99/132 | 49 | 324 | 1899 | 2526 | 1107 (11.2) | 0 | 125 | 2/1 | 45 | 7/14 |
| 120 | 3 | 127 | 103/134 | 53 | 268 | 2300 | 3034 | 1435 (13.9) | 149 | 127 | 2/1 | 50 | 8/14 |

### Coletas por dia: 25 | Chefe derrotado no dia: 25 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: dia 25
- Desejos realizados: 42 (dia 60: 30); desistiram de esperar: 11
- Vizinhos no fim: anões +100, Ordem +46, Culto -37; tratados em vigor: 2; fama: justiça +75, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3470 de comida vendida; 1665 de ouro em vendas e 15884 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 224 (8.6) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 3 | 58 | 36/79 | 69 | 186 | 208 | 29 | 308 (8.6) | 0 | 58 | 1/0 | 6 | 2/10 |
| 40 | 3 | 72 | 46/95 | 71 | 325 | 396 | 60 | 591 (12.8) | 40 | 72 | 1/0 | 11 | 2/10 |
| 50 | 3 | 78 | 56/96 | 73 | 309 | 638 | 92 | 700 (12.5) | 33 | 78 | 2/0 | 16 | 3/12 |
| 60 | 3 | 96 | 66/96 | 66 | 303 | 823 | 484 | 863 (13.1) | 63 | 96 | 2/1 | 21 | 4/12 |
| 70 | 3 | 96 | 76/96 | 60 | 365 | 1514 | 1104 | 1052 (13.8) | 110 | 96 | 2/1 | 26 | 4/12 |
| 80 | 3 | 97 | 86/96 | 50 | 368 | 2106 | 1717 | 1004 (11.7) | 0 | 97 | 2/1 | 31 | 5/12 |
| 90 | 3 | 97 | 90/96 | 52 | 416 | 2778 | 2349 | 1159 (12.9) | 69 | 97 | 2/1 | 36 | 6/12 |
| 100 | 3 | 113 | 96/152 | 51 | 218 | 3211 | 2728 | 1365 (14.2) | 158 | 113 | 2/1 | 41 | 7/12 |
| 110 | 3 | 136 | 98/168 | 50 | 387 | 3567 | 2946 | 1137 (11.6) | 0 | 136 | 2/1 | 46 | 7/12 |
| 120 | 3 | 139 | 104/170 | 53 | 272 | 4130 | 3347 | 1469 (14.1) | 164 | 139 | 2/1 | 51 | 8/12 |

### Coletas por dia: 40 | Chefe derrotado no dia: 15 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 10
- Reino da Alta Fantasia: dia 16
- Desejos realizados: 34 (dia 60: 34); desistiram de esperar: 17
- Vizinhos no fim: anões +96, Ordem +43, Culto -33; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 284 de ouro de soldo em 120 dias
- Mercado: 4110 de comida vendida; 1976 de ouro em vendas e 16764 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 49 | 32 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 5 | 8/15 | 45 | 9 | 54 | 30 | 24 (3.0) | 0 | 5 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 49 | 10 | 85 | 19 | 32 (4.0) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 10/15 | 53 | 30 | 108 | 42 | 47 (4.7) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 2 | 29 | 18/39 | 55 | 59 | 31 | 8 | 174 (9.7) | 0 | 29 | 1/0 | 0 | 0/0 |
| 20 | 3 | 48 | 27/67 | 66 | 149 | 14 | 8 | 355 (13.1) | 34 | 48 | 1/0 | 4 | 1/5 |
| 30 | 3 | 62 | 37/91 | 72 | 120 | 184 | 40 | 360 (9.7) | 0 | 62 | 1/0 | 9 | 2/12 |
| 40 | 3 | 73 | 50/96 | 71 | 165 | 446 | 84 | 618 (12.4) | 26 | 73 | 1/0 | 14 | 2/12 |
| 50 | 3 | 81 | 60/96 | 72 | 274 | 803 | 275 | 707 (11.8) | 7 | 81 | 2/1 | 19 | 3/12 |
| 60 | 3 | 93 | 70/96 | 64 | 286 | 1248 | 753 | 877 (12.5) | 40 | 93 | 2/1 | 24 | 4/12 |
| 70 | 3 | 93 | 80/96 | 53 | 312 | 2032 | 1442 | 1071 (13.4) | 90 | 93 | 2/1 | 29 | 4/12 |
| 80 | 3 | 93 | 86/96 | 49 | 337 | 2777 | 2147 | 1007 (11.7) | 0 | 93 | 2/1 | 34 | 5/12 |
| 90 | 3 | 93 | 90/96 | 52 | 346 | 3583 | 2816 | 1132 (12.6) | 50 | 93 | 2/1 | 39 | 6/12 |
| 100 | 3 | 94 | 92/96 | 52 | 141 | 4269 | 3380 | 1295 (14.1) | 143 | 94 | 2/1 | 44 | 7/13 |
| 110 | 3 | 113 | 94/96 | 50 | 168 | 4789 | 3740 | 1071 (11.4) | 0 | 113 | 2/1 | 49 | 7/13 |
| 120 | 3 | 127 | 96/152 | 51 | 165 | 5402 | 4258 | 1362 (14.2) | 156 | 127 | 2/1 | 54 | 8/14 |

### Coletas por dia: 25 | Chefe derrotado no dia: nunca | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: não alcançado
- Desejos realizados: 30 (dia 60: 30); desistiram de esperar: 16
- Vizinhos no fim: anões +98, Ordem +44, Culto -34; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3460 de comida vendida; 1676 de ouro em vendas e 16511 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 224 (8.6) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 2 | 58 | 36/91 | 68 | 158 | 228 | 24 | 298 (8.3) | 0 | 58 | 1/0 | 6 | 2/10 |
| 40 | 2 | 72 | 46/95 | 71 | 247 | 386 | 65 | 591 (12.8) | 40 | 72 | 1/0 | 11 | 2/10 |
| 50 | 2 | 77 | 56/96 | 73 | 253 | 593 | 77 | 700 (12.5) | 33 | 77 | 2/1 | 16 | 3/12 |
| 60 | 2 | 95 | 66/96 | 65 | 346 | 844 | 489 | 857 (13.0) | 60 | 95 | 2/1 | 21 | 4/12 |
| 70 | 2 | 95 | 76/96 | 56 | 369 | 1538 | 1139 | 1052 (13.8) | 110 | 95 | 2/1 | 26 | 4/12 |
| 80 | 2 | 95 | 84/96 | 50 | 380 | 2210 | 1832 | 1004 (12.0) | 0 | 95 | 2/1 | 31 | 5/12 |
| 90 | 2 | 95 | 90/96 | 50 | 408 | 2858 | 2450 | 1156 (12.8) | 67 | 95 | 2/1 | 36 | 6/12 |
| 100 | 2 | 96 | 92/96 | 50 | 405 | 3522 | 3002 | 1320 (14.3) | 160 | 96 | 2/1 | 41 | 7/12 |
| 110 | 2 | 96 | 92/96 | 50 | 297 | 4229 | 3678 | 991 (10.8) | 0 | 96 | 2/1 | 46 | 7/12 |
| 120 | 2 | 96 | 94/96 | 52 | 284 | 4853 | 4283 | 1233 (13.1) | 86 | 96 | 2/1 | 51 | 8/13 |
