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
- Reino Renascido: dia 17
- Reino da Alta Fantasia: dia 30
- Desejos realizados: 36 (dia 60: 28); desistiram de esperar: 11
- Vizinhos no fim: anões +100, Ordem +45, Culto -36; tratados em vigor: 2; fama: justiça +74, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 49 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 256 de ouro de soldo em 120 dias
- Mercado: 3840 de comida vendida; 1880 de ouro em vendas e 15989 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 1 | 8 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 4 | 8/15 | 45 | 14 | 5 | 6 | 19 (2.4) | 0 | 4 | 1/0 | 0 | 0/0 |
| 3 | 0 | 5 | 8/15 | 49 | 12 | 9 | 9 | 21 (2.6) | 0 | 5 | 1/0 | 0 | 0/0 |
| 5 | 0 | 7 | 10/15 | 51 | 24 | 18 | 9 | 26 (2.6) | 0 | 7 | 1/0 | 0 | 0/0 |
| 10 | 1 | 18 | 16/27 | 56 | 93 | 4 | 16 | 107 (6.7) | 0 | 18 | 1/0 | 0 | 0/0 |
| 20 | 2 | 30 | 23/35 | 62 | 152 | 19 | 42 | 256 (11.1) | 0 | 30 | 1/0 | 1 | 1/5 |
| 30 | 3 | 47 | 33/47 | 68 | 196 | 145 | 37 | 261 (7.9) | 0 | 47 | 1/0 | 6 | 2/11 |
| 40 | 3 | 61 | 43/59 | 72 | 198 | 141 | 67 | 540 (12.6) | 30 | 61 | 1/0 | 11 | 2/11 |
| 50 | 3 | 66 | 53/60 | 75 | 276 | 234 | 99 | 646 (12.2) | 21 | 66 | 2/1 | 16 | 3/13 |
| 60 | 3 | 100 | 63/124 | 67 | 253 | 114 | 185 | 809 (12.8) | 52 | 100 | 2/1 | 21 | 4/13 |
| 70 | 3 | 102 | 73/132 | 61 | 335 | 578 | 709 | 998 (13.7) | 97 | 102 | 2/1 | 26 | 4/13 |
| 80 | 3 | 102 | 83/132 | 52 | 408 | 1065 | 1355 | 955 (11.5) | 0 | 102 | 2/1 | 31 | 5/13 |
| 90 | 3 | 103 | 89/132 | 52 | 401 | 1558 | 1895 | 1115 (12.5) | 48 | 103 | 2/1 | 36 | 6/13 |
| 100 | 3 | 107 | 97/132 | 50 | 390 | 1920 | 2246 | 1355 (14.0) | 128 | 107 | 2/1 | 41 | 7/13 |
| 110 | 3 | 127 | 101/134 | 48 | 348 | 2058 | 2518 | 1133 (11.2) | 0 | 127 | 2/1 | 46 | 7/13 |
| 120 | 3 | 127 | 105/134 | 53 | 425 | 2533 | 3185 | 1460 (13.9) | 149 | 127 | 2/1 | 51 | 8/13 |

### Coletas por dia: 25 | Chefe derrotado no dia: 25 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: dia 25
- Desejos realizados: 30 (dia 60: 30); desistiram de esperar: 15
- Vizinhos no fim: anões +100, Ordem +46, Culto -37; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3470 de comida vendida; 1667 de ouro em vendas e 16485 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 224 (8.6) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 3 | 58 | 36/83 | 69 | 168 | 257 | 28 | 302 (8.4) | 0 | 58 | 1/0 | 6 | 2/10 |
| 40 | 3 | 72 | 46/95 | 71 | 328 | 456 | 53 | 591 (12.8) | 39 | 72 | 1/0 | 11 | 2/10 |
| 50 | 3 | 78 | 56/96 | 73 | 250 | 662 | 41 | 700 (12.5) | 33 | 78 | 2/1 | 16 | 3/12 |
| 60 | 3 | 96 | 66/96 | 66 | 354 | 856 | 479 | 861 (13.0) | 62 | 96 | 2/1 | 21 | 4/12 |
| 70 | 3 | 96 | 76/96 | 60 | 367 | 1583 | 1129 | 1052 (13.8) | 110 | 96 | 2/1 | 26 | 4/12 |
| 80 | 3 | 97 | 86/96 | 51 | 398 | 2175 | 1738 | 1004 (11.7) | 0 | 97 | 2/1 | 31 | 5/12 |
| 90 | 3 | 97 | 90/96 | 52 | 412 | 2850 | 2370 | 1159 (12.9) | 69 | 97 | 2/1 | 36 | 6/12 |
| 100 | 3 | 98 | 92/96 | 53 | 286 | 3565 | 2955 | 1327 (14.4) | 165 | 98 | 2/1 | 41 | 7/12 |
| 110 | 3 | 98 | 92/96 | 50 | 296 | 4239 | 3617 | 1005 (10.9) | 0 | 98 | 2/1 | 46 | 7/12 |
| 120 | 3 | 112 | 96/152 | 51 | 178 | 4662 | 4102 | 1255 (13.1) | 84 | 112 | 2/1 | 51 | 8/12 |

### Coletas por dia: 40 | Chefe derrotado no dia: 15 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 10
- Reino da Alta Fantasia: dia 16
- Desejos realizados: 34 (dia 60: 34); desistiram de esperar: 17
- Vizinhos no fim: anões +96, Ordem +43, Culto -33; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 284 de ouro de soldo em 120 dias
- Mercado: 4110 de comida vendida; 1976 de ouro em vendas e 16844 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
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
| 60 | 3 | 93 | 70/96 | 64 | 321 | 1242 | 751 | 877 (12.5) | 40 | 93 | 2/1 | 24 | 4/12 |
| 70 | 3 | 93 | 80/96 | 53 | 311 | 2074 | 1456 | 1071 (13.4) | 90 | 93 | 2/1 | 29 | 4/12 |
| 80 | 3 | 93 | 86/96 | 49 | 337 | 2720 | 2161 | 1007 (11.7) | 0 | 93 | 2/1 | 34 | 5/12 |
| 90 | 3 | 93 | 90/96 | 52 | 346 | 3532 | 2830 | 1132 (12.6) | 50 | 93 | 2/1 | 39 | 6/12 |
| 100 | 3 | 94 | 92/96 | 52 | 141 | 4224 | 3394 | 1295 (14.1) | 143 | 94 | 2/1 | 44 | 7/13 |
| 110 | 3 | 113 | 94/96 | 50 | 168 | 4750 | 3754 | 1071 (11.4) | 0 | 113 | 2/1 | 49 | 7/13 |
| 120 | 3 | 127 | 96/152 | 51 | 165 | 5369 | 4280 | 1362 (14.2) | 156 | 127 | 2/1 | 54 | 8/14 |

### Coletas por dia: 25 | Chefe derrotado no dia: nunca | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: não alcançado
- Desejos realizados: 30 (dia 60: 30); desistiram de esperar: 16
- Vizinhos no fim: anões +100, Ordem +46, Culto -37; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3480 de comida vendida; 1674 de ouro em vendas e 16180 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 224 (8.6) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 2 | 58 | 36/87 | 68 | 215 | 242 | 20 | 312 (8.7) | 0 | 58 | 1/0 | 6 | 2/10 |
| 40 | 2 | 72 | 46/95 | 71 | 257 | 431 | 55 | 591 (12.8) | 40 | 72 | 1/0 | 11 | 2/10 |
| 50 | 2 | 77 | 56/96 | 73 | 240 | 662 | 93 | 700 (12.5) | 33 | 77 | 2/1 | 16 | 3/12 |
| 60 | 2 | 95 | 66/96 | 65 | 334 | 910 | 523 | 861 (13.0) | 62 | 95 | 2/1 | 21 | 4/12 |
| 70 | 2 | 95 | 76/96 | 56 | 347 | 1646 | 1173 | 1052 (13.8) | 110 | 95 | 2/1 | 26 | 4/12 |
| 80 | 2 | 95 | 84/96 | 50 | 360 | 2315 | 1870 | 1004 (12.0) | 0 | 95 | 2/1 | 31 | 5/12 |
| 90 | 2 | 96 | 90/96 | 51 | 422 | 2961 | 2428 | 1156 (12.8) | 67 | 96 | 2/1 | 36 | 6/12 |
| 100 | 2 | 97 | 92/96 | 52 | 290 | 3712 | 3018 | 1325 (14.4) | 164 | 97 | 2/1 | 41 | 7/12 |
| 110 | 2 | 98 | 94/96 | 52 | 282 | 4395 | 3596 | 1005 (10.7) | 0 | 98 | 2/1 | 46 | 7/12 |
| 120 | 2 | 116 | 94/168 | 50 | 296 | 4773 | 3957 | 1251 (13.3) | 82 | 116 | 2/1 | 51 | 8/12 |
