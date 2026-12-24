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
- Desejos realizados: 38 (dia 60: 28); desistiram de esperar: 12
- Vizinhos no fim: anões +100, Ordem +39, Culto -7, elfos +35, tribos +99; emissários recebidos: 29; conflitos entre povos: 8; tratados em vigor: 6; fama: justiça +75, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3470 de comida vendida; 1698 de ouro em vendas e 15545 em compras; comida a 0.77 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 1 | 8 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 4 | 8/15 | 45 | 14 | 5 | 6 | 19 (2.4) | 0 | 4 | 1/0 | 0 | 0/0 |
| 3 | 0 | 5 | 8/15 | 49 | 12 | 9 | 9 | 21 (2.6) | 0 | 5 | 1/0 | 0 | 0/0 |
| 5 | 0 | 7 | 10/15 | 51 | 24 | 18 | 9 | 26 (2.6) | 0 | 7 | 1/0 | 0 | 0/0 |
| 10 | 1 | 18 | 16/27 | 56 | 93 | 7 | 14 | 107 (6.7) | 0 | 18 | 1/0 | 0 | 0/0 |
| 20 | 2 | 30 | 25/31 | 63 | 119 | 7 | 24 | 237 (9.5) | 0 | 30 | 1/0 | 0 | 1/5 |
| 30 | 3 | 48 | 35/47 | 69 | 208 | 75 | 22 | 207 (5.9) | 0 | 48 | 1/0 | 5 | 2/12 |
| 40 | 3 | 62 | 45/59 | 72 | 260 | 93 | 64 | 585 (13.0) | 43 | 62 | 1/0 | 10 | 2/12 |
| 50 | 3 | 68 | 56/60 | 76 | 289 | 317 | 118 | 686 (12.2) | 31 | 68 | 1/0 | 15 | 3/14 |
| 60 | 3 | 87 | 66/132 | 68 | 318 | 281 | 213 | 595 (9.0) | 0 | 87 | 2/1 | 20 | 4/14 |
| 70 | 3 | 87 | 76/132 | 59 | 391 | 795 | 831 | 853 (11.2) | 0 | 87 | 2/1 | 25 | 4/14 |
| 80 | 3 | 105 | 84/132 | 50 | 287 | 1152 | 1496 | 899 (10.7) | 0 | 105 | 2/1 | 30 | 5/14 |
| 90 | 3 | 123 | 90/132 | 52 | 381 | 1257 | 1746 | 1274 (14.2) | 145 | 123 | 2/1 | 35 | 6/14 |
| 100 | 3 | 125 | 98/132 | 50 | 433 | 1744 | 2258 | 1544 (15.8) | 261 | 125 | 2/1 | 40 | 7/14 |
| 110 | 3 | 127 | 98/132 | 48 | 417 | 2175 | 2760 | 1183 (12.1) | 4 | 127 | 2/1 | 45 | 7/14 |
| 120 | 3 | 130 | 104/134 | 53 | 438 | 2480 | 3106 | 1455 (14.0) | 154 | 130 | 2/1 | 50 | 8/14 |

### Coletas por dia: 25 | Chefe derrotado no dia: 25 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: dia 25
- Desejos realizados: 40 (dia 60: 31); desistiram de esperar: 13
- Vizinhos no fim: anões +100, Ordem +38, Culto -8, elfos +36, tribos +99; emissários recebidos: 29; conflitos entre povos: 8; tratados em vigor: 6; fama: justiça +77, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 51 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 264 de ouro de soldo em 120 dias
- Mercado: 3590 de comida vendida; 1714 de ouro em vendas e 16316 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 174 (6.7) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 3 | 68 | 36/79 | 72 | 150 | 204 | 30 | 324 (9.0) | 0 | 68 | 1/0 | 6 | 2/10 |
| 40 | 3 | 86 | 47/95 | 69 | 187 | 365 | 79 | 731 (15.6) | 124 | 86 | 1/0 | 11 | 2/10 |
| 50 | 3 | 95 | 58/96 | 77 | 198 | 658 | 64 | 838 (14.4) | 116 | 95 | 1/0 | 16 | 3/12 |
| 60 | 3 | 96 | 68/96 | 68 | 344 | 1074 | 533 | 872 (12.8) | 54 | 96 | 2/1 | 21 | 4/12 |
| 70 | 3 | 96 | 78/96 | 59 | 382 | 1746 | 1177 | 1070 (13.7) | 105 | 96 | 2/1 | 26 | 4/12 |
| 80 | 3 | 96 | 86/96 | 49 | 391 | 2510 | 1917 | 1009 (11.7) | 0 | 96 | 2/1 | 31 | 5/12 |
| 90 | 3 | 97 | 90/96 | 53 | 323 | 3221 | 2481 | 1164 (12.9) | 72 | 97 | 2/1 | 36 | 6/12 |
| 100 | 3 | 98 | 92/96 | 53 | 180 | 3920 | 3073 | 1331 (14.5) | 168 | 98 | 2/1 | 41 | 7/12 |
| 110 | 3 | 118 | 98/168 | 52 | 215 | 4359 | 3289 | 1025 (10.5) | 0 | 118 | 2/1 | 46 | 7/12 |
| 120 | 3 | 120 | 102/170 | 49 | 449 | 4911 | 3812 | 1310 (12.8) | 58 | 120 | 2/1 | 51 | 8/12 |

### Coletas por dia: 40 | Chefe derrotado no dia: 15 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 10
- Reino da Alta Fantasia: dia 16
- Desejos realizados: 45 (dia 60: 33); desistiram de esperar: 14
- Vizinhos no fim: anões +100, Ordem +39, Culto -8, elfos +30, tribos +99; emissários recebidos: 29; conflitos entre povos: 8; tratados em vigor: 6; fama: justiça +78, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 51 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 276 de ouro de soldo em 120 dias
- Mercado: 3910 de comida vendida; 1866 de ouro em vendas e 16469 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 49 | 32 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 5 | 8/15 | 45 | 9 | 54 | 30 | 24 (3.0) | 0 | 5 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 49 | 10 | 85 | 19 | 32 (4.0) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 10/15 | 53 | 30 | 108 | 42 | 47 (4.7) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 2 | 28 | 18/39 | 55 | 58 | 43 | 11 | 166 (9.2) | 0 | 28 | 1/0 | 0 | 0/0 |
| 20 | 3 | 48 | 27/71 | 65 | 132 | 66 | 3 | 340 (12.6) | 24 | 48 | 1/0 | 4 | 1/3 |
| 30 | 3 | 62 | 37/91 | 71 | 112 | 260 | 14 | 321 (8.7) | 0 | 62 | 1/0 | 9 | 2/10 |
| 40 | 3 | 72 | 49/96 | 71 | 161 | 510 | 95 | 614 (12.5) | 32 | 72 | 1/0 | 14 | 2/10 |
| 50 | 3 | 75 | 59/96 | 72 | 275 | 820 | 218 | 721 (12.2) | 22 | 75 | 2/1 | 19 | 3/10 |
| 60 | 3 | 93 | 69/96 | 64 | 294 | 1157 | 672 | 841 (12.2) | 24 | 93 | 2/1 | 24 | 4/10 |
| 70 | 3 | 94 | 79/96 | 58 | 348 | 2082 | 1309 | 1057 (13.4) | 88 | 94 | 2/1 | 29 | 4/10 |
| 80 | 3 | 94 | 87/96 | 49 | 360 | 2885 | 2036 | 1016 (11.7) | 0 | 94 | 2/1 | 34 | 5/10 |
| 90 | 3 | 95 | 91/96 | 51 | 369 | 3733 | 2649 | 1142 (12.5) | 49 | 95 | 2/1 | 39 | 6/10 |
| 100 | 3 | 96 | 95/96 | 52 | 389 | 4619 | 3251 | 1320 (13.9) | 136 | 96 | 2/1 | 44 | 7/10 |
| 110 | 3 | 132 | 99/168 | 51 | 281 | 4868 | 3445 | 1128 (11.4) | 0 | 132 | 2/1 | 49 | 7/10 |
| 120 | 3 | 134 | 101/168 | 52 | 219 | 5655 | 4005 | 1402 (13.9) | 142 | 134 | 2/1 | 54 | 8/10 |

### Coletas por dia: 25 | Chefe derrotado no dia: nunca | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: não alcançado
- Desejos realizados: 40 (dia 60: 32); desistiram de esperar: 11
- Vizinhos no fim: anões +100, Ordem +38, Culto -8, elfos +36, tribos +99; emissários recebidos: 29; conflitos entre povos: 8; tratados em vigor: 6; fama: justiça +77, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 51 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 264 de ouro de soldo em 120 dias
- Mercado: 3590 de comida vendida; 1726 de ouro em vendas e 16377 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 174 (6.7) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 2 | 68 | 36/83 | 71 | 207 | 225 | 26 | 328 (9.1) | 0 | 68 | 1/0 | 6 | 2/10 |
| 40 | 2 | 86 | 46/95 | 70 | 251 | 280 | 44 | 723 (15.7) | 128 | 86 | 1/0 | 11 | 2/10 |
| 50 | 2 | 94 | 57/96 | 76 | 311 | 583 | 149 | 827 (14.5) | 117 | 94 | 1/0 | 16 | 3/14 |
| 60 | 2 | 95 | 67/96 | 68 | 307 | 948 | 555 | 863 (12.9) | 55 | 95 | 2/1 | 21 | 4/14 |
| 70 | 2 | 95 | 77/96 | 59 | 391 | 1686 | 1199 | 1060 (13.8) | 106 | 95 | 2/1 | 26 | 4/14 |
| 80 | 2 | 96 | 85/96 | 50 | 392 | 2378 | 1867 | 1000 (11.8) | 0 | 96 | 2/1 | 31 | 5/14 |
| 90 | 2 | 98 | 93/96 | 53 | 406 | 3109 | 2362 | 1180 (12.7) | 59 | 98 | 2/1 | 36 | 6/14 |
| 100 | 2 | 118 | 99/170 | 54 | 339 | 3436 | 2562 | 1402 (14.2) | 158 | 118 | 2/1 | 41 | 7/14 |
| 110 | 2 | 134 | 103/170 | 51 | 285 | 3937 | 3055 | 1174 (11.4) | 0 | 134 | 2/1 | 46 | 7/14 |
| 120 | 2 | 135 | 105/170 | 52 | 363 | 4559 | 3648 | 1447 (13.8) | 141 | 135 | 2/1 | 51 | 8/14 |
