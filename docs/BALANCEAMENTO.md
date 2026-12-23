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
- Desejos realizados: 43 (dia 60: 28); desistiram de esperar: 16
- Vizinhos no fim: anões +98, Ordem +44, Culto -34; tratados em vigor: 2; fama: justiça +75, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 49 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 260 de ouro de soldo em 120 dias
- Mercado: 3890 de comida vendida; 1895 de ouro em vendas e 15982 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 1 | 8 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 4 | 8/15 | 45 | 14 | 5 | 6 | 19 (2.4) | 0 | 4 | 1/0 | 0 | 0/0 |
| 3 | 0 | 5 | 8/15 | 49 | 12 | 9 | 9 | 21 (2.6) | 0 | 5 | 1/0 | 0 | 0/0 |
| 5 | 0 | 7 | 10/15 | 51 | 24 | 18 | 9 | 26 (2.6) | 0 | 7 | 1/0 | 0 | 0/0 |
| 10 | 1 | 18 | 16/27 | 56 | 93 | 7 | 14 | 107 (6.7) | 0 | 18 | 1/0 | 0 | 0/0 |
| 20 | 2 | 30 | 23/35 | 62 | 144 | 19 | 16 | 255 (11.1) | 0 | 30 | 1/0 | 1 | 1/5 |
| 30 | 3 | 52 | 33/47 | 67 | 146 | 79 | 23 | 334 (10.1) | 0 | 52 | 1/0 | 6 | 2/11 |
| 40 | 3 | 68 | 43/59 | 71 | 124 | 25 | 12 | 598 (13.9) | 68 | 68 | 1/0 | 11 | 2/11 |
| 50 | 3 | 73 | 53/60 | 74 | 235 | 226 | 162 | 709 (13.4) | 62 | 73 | 1/0 | 16 | 3/13 |
| 60 | 3 | 91 | 63/124 | 67 | 182 | 253 | 197 | 732 (11.6) | 0 | 91 | 2/1 | 21 | 4/13 |
| 70 | 3 | 93 | 73/132 | 61 | 327 | 714 | 734 | 927 (12.7) | 50 | 93 | 2/1 | 26 | 4/13 |
| 80 | 3 | 107 | 83/132 | 52 | 251 | 993 | 1282 | 927 (11.2) | 0 | 107 | 2/1 | 31 | 5/13 |
| 90 | 3 | 111 | 89/132 | 52 | 332 | 1355 | 1817 | 1186 (13.3) | 94 | 111 | 2/1 | 36 | 6/13 |
| 100 | 3 | 112 | 91/132 | 49 | 343 | 1784 | 2339 | 1379 (15.2) | 192 | 112 | 2/1 | 41 | 7/14 |
| 110 | 3 | 113 | 93/132 | 50 | 153 | 2254 | 2884 | 1044 (11.2) | 0 | 113 | 2/1 | 46 | 7/14 |
| 120 | 3 | 114 | 95/132 | 54 | 184 | 2700 | 3436 | 1286 (13.5) | 114 | 114 | 2/1 | 51 | 8/14 |

### Coletas por dia: 25 | Chefe derrotado no dia: 25 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: dia 25
- Desejos realizados: 30 (dia 60: 30); desistiram de esperar: 15
- Vizinhos no fim: anões +100, Ordem +46, Culto -37; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3480 de comida vendida; 1672 de ouro em vendas e 16489 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 224 (8.6) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 3 | 58 | 36/79 | 69 | 214 | 241 | 29 | 310 (8.6) | 0 | 58 | 1/0 | 6 | 2/10 |
| 40 | 3 | 72 | 46/95 | 71 | 330 | 444 | 58 | 591 (12.8) | 40 | 72 | 1/0 | 11 | 2/10 |
| 50 | 3 | 78 | 56/96 | 73 | 250 | 641 | 52 | 700 (12.5) | 33 | 78 | 2/1 | 16 | 3/12 |
| 60 | 3 | 96 | 66/96 | 66 | 354 | 847 | 492 | 861 (13.0) | 62 | 96 | 2/1 | 21 | 4/12 |
| 70 | 3 | 96 | 76/96 | 60 | 367 | 1556 | 1152 | 1052 (13.8) | 110 | 96 | 2/1 | 26 | 4/12 |
| 80 | 3 | 97 | 86/96 | 51 | 398 | 2190 | 1775 | 1004 (11.7) | 0 | 97 | 2/1 | 31 | 5/12 |
| 90 | 3 | 97 | 90/96 | 52 | 412 | 2928 | 2419 | 1159 (12.9) | 69 | 97 | 2/1 | 36 | 6/12 |
| 100 | 3 | 98 | 92/96 | 53 | 286 | 3634 | 3000 | 1327 (14.4) | 165 | 98 | 2/1 | 41 | 7/12 |
| 110 | 3 | 98 | 92/96 | 50 | 296 | 4365 | 3676 | 1005 (10.9) | 0 | 98 | 2/1 | 46 | 7/12 |
| 120 | 3 | 112 | 96/152 | 51 | 178 | 4824 | 4169 | 1255 (13.1) | 84 | 112 | 2/1 | 51 | 8/12 |

### Coletas por dia: 40 | Chefe derrotado no dia: 15 | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 10
- Reino da Alta Fantasia: dia 16
- Desejos realizados: 33 (dia 60: 33); desistiram de esperar: 16
- Vizinhos no fim: anões +96, Ordem +43, Culto -33; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 260 de ouro de soldo em 120 dias
- Mercado: 4110 de comida vendida; 1973 de ouro em vendas e 16692 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 2 | 8/14 | 42 | 11 | 49 | 32 | 17 (2.1) | 0 | 2 | 1/0 | 0 | 0/0 |
| 2 | 0 | 5 | 8/15 | 45 | 9 | 54 | 30 | 24 (3.0) | 0 | 5 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 49 | 10 | 85 | 19 | 32 (4.0) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 10/15 | 53 | 30 | 108 | 42 | 47 (4.7) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 2 | 29 | 18/39 | 55 | 59 | 28 | 6 | 174 (9.7) | 0 | 29 | 1/0 | 0 | 0/0 |
| 20 | 3 | 48 | 27/67 | 66 | 132 | 130 | 6 | 357 (13.2) | 35 | 48 | 1/0 | 3 | 1/3 |
| 30 | 3 | 61 | 37/87 | 71 | 108 | 329 | 43 | 366 (9.9) | 0 | 61 | 1/0 | 8 | 2/10 |
| 40 | 3 | 73 | 48/96 | 71 | 144 | 559 | 50 | 596 (12.4) | 27 | 73 | 1/0 | 13 | 2/10 |
| 50 | 3 | 81 | 58/96 | 73 | 257 | 854 | 227 | 707 (12.2) | 21 | 81 | 2/1 | 18 | 3/10 |
| 60 | 3 | 93 | 68/96 | 65 | 290 | 1239 | 697 | 859 (12.6) | 44 | 93 | 2/1 | 23 | 4/10 |
| 70 | 3 | 93 | 78/96 | 54 | 305 | 2044 | 1386 | 1049 (13.4) | 92 | 93 | 2/1 | 28 | 4/10 |
| 80 | 3 | 93 | 86/96 | 49 | 336 | 2853 | 2079 | 1000 (11.6) | 0 | 93 | 2/1 | 33 | 5/10 |
| 90 | 3 | 93 | 90/96 | 52 | 348 | 3641 | 2740 | 1130 (12.6) | 49 | 93 | 2/1 | 38 | 6/10 |
| 100 | 3 | 93 | 92/96 | 52 | 254 | 4563 | 3418 | 1294 (14.1) | 143 | 93 | 2/1 | 43 | 7/11 |
| 110 | 3 | 112 | 92/96 | 50 | 211 | 5158 | 3778 | 1072 (11.7) | 0 | 112 | 2/1 | 48 | 7/11 |
| 120 | 3 | 126 | 96/152 | 51 | 180 | 5771 | 4296 | 1362 (14.2) | 156 | 126 | 2/1 | 53 | 8/12 |

### Coletas por dia: 25 | Chefe derrotado no dia: nunca | Dias simulados: 120

- O Despertar da Coroa: dia 5
- Reino Renascido: dia 12
- Reino da Alta Fantasia: não alcançado
- Desejos realizados: 30 (dia 60: 30); desistiram de esperar: 16
- Vizinhos no fim: anões +100, Ordem +46, Culto -37; tratados em vigor: 2; fama: justiça +76, generosidade +100, devoção +10
- Intriga: desvios descobertos 0; ouro ainda sumido 0
- Mundo vivo: 3 de 3 aldeias de pé no fim; 50 ajudas dadas; no máximo 2 notícias num relatório
- Guarda Real: 1 esquadra(s) no fim; 268 de ouro de soldo em 120 dias
- Mercado: 3480 de comida vendida; 1677 de ouro em vendas e 16183 em compras; comida a 0.51 a unidade no dia 60 e 0.47 no fim
- Alarmes: nenhum

| Dia | Era | Desenv. | Povo | Feliz. | Ouro | Madeira | Pedra | Comida (dias) | Estragou | Obras | Castelo/alas | Exped. | Hordas/saques |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 1 | 8/14 | 42 | 8 | 30 | 20 | 12 (1.5) | 0 | 1 | 1/0 | 0 | 0/0 |
| 2 | 0 | 3 | 8/15 | 45 | 11 | 43 | 20 | 9 (1.1) | 0 | 3 | 1/0 | 0 | 0/0 |
| 3 | 0 | 6 | 8/15 | 47 | 12 | 73 | 34 | 21 (2.6) | 0 | 6 | 1/0 | 0 | 0/0 |
| 5 | 1 | 8 | 9/15 | 53 | 10 | 80 | 34 | 49 (5.4) | 0 | 8 | 1/0 | 0 | 0/0 |
| 10 | 1 | 22 | 17/39 | 56 | 102 | 34 | 28 | 76 (4.5) | 0 | 22 | 1/0 | 0 | 0/0 |
| 20 | 2 | 36 | 26/67 | 64 | 172 | 52 | 30 | 224 (8.6) | 0 | 36 | 1/0 | 1 | 1/3 |
| 30 | 2 | 58 | 36/87 | 68 | 215 | 236 | 24 | 312 (8.7) | 0 | 58 | 1/0 | 6 | 2/10 |
| 40 | 2 | 73 | 46/96 | 70 | 170 | 379 | 28 | 591 (12.8) | 40 | 73 | 1/0 | 11 | 2/10 |
| 50 | 2 | 77 | 56/96 | 73 | 242 | 641 | 107 | 700 (12.5) | 33 | 77 | 2/1 | 16 | 3/12 |
| 60 | 2 | 95 | 66/96 | 65 | 335 | 901 | 523 | 861 (13.0) | 62 | 95 | 2/1 | 21 | 4/12 |
| 70 | 2 | 95 | 76/96 | 56 | 348 | 1583 | 1177 | 1052 (13.8) | 110 | 95 | 2/1 | 26 | 4/12 |
| 80 | 2 | 95 | 84/96 | 50 | 361 | 2282 | 1868 | 1004 (12.0) | 0 | 95 | 2/1 | 31 | 5/12 |
| 90 | 2 | 96 | 90/96 | 51 | 423 | 2949 | 2420 | 1156 (12.8) | 67 | 96 | 2/1 | 36 | 6/12 |
| 100 | 2 | 97 | 92/96 | 52 | 288 | 3658 | 3006 | 1325 (14.4) | 164 | 97 | 2/1 | 41 | 7/12 |
| 110 | 2 | 98 | 94/96 | 52 | 281 | 4395 | 3580 | 1005 (10.7) | 0 | 98 | 2/1 | 46 | 7/12 |
| 120 | 2 | 116 | 94/168 | 50 | 295 | 4758 | 3939 | 1251 (13.3) | 82 | 116 | 2/1 | 51 | 8/12 |
