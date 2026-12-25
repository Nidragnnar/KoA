#pragma once
#include <string>
#include <utility>
#include <vector>

#include "Desenho.h"

namespace gen {

// Versões de cada era (1 = Despertar, 2 = Renascido, 3 = Alta Fantasia) a partir da arte da era das cinzas.
// Recolorir em vez de redesenhar mantém o estilo da arte importada (NidraIA): o mesmo mundo, mais vivo.
// Devolve os sprites novos com o nome "<original>_e<era>".
std::vector<std::pair<std::string, Img>> gerarEras(const std::vector<std::pair<std::string, Img>>& base);

// 1.40: a terra dos povos, também a partir da arte importada: "norte_*" (o chão, os pinheiros e as pedras do Vale do Lobo
// debaixo de neve), "serra_terreno_5_*" (a rocha da serra de Pedra-Funda) e "povo_culto_tenda" (a tenda das tribos em pano queimado)
std::vector<std::pair<std::string, Img>> gerarTerrasDosPovos(const std::vector<std::pair<std::string, Img>>& base);

// 1.21: bordas irregulares entre chãos. Para cada tile "..terreno_<t>_0.." (menos o muro), 16 recortes do mesmo chão:
// "<nome>_b<m>": m = lado * 3 + variante (lados 0 cima, 1 baixo, 2 esquerda, 3 direita) e 12 a 15 os cantos
// (cima-esquerda, cima-direita, baixo-esquerda, baixo-direita). O jogo desenha o recorte por cima do vizinho mais fraco
std::vector<std::pair<std::string, Img>> gerarBordas(const std::vector<std::pair<std::string, Img>>& base);

}
