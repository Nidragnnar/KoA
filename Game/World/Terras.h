#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <nlohmann/json_fwd.hpp>

#include "Game/Inventory/Inventory.h"

// 1.40: a terra de um povo vizinho, para visitar a pé ("terra" em Data/World/terra_<povo>.json): quem lidera, quem anda
// por lá e o lugar que dá uma bênção. Só dados; as regras ficam no World (WorldVisitas.cpp)
namespace koa {

struct LugarTerraDef {
    glm::ivec2 tile{0};
    std::string nome, texto;     // o rótulo do E e o que se sente ali
    bool cura = false;           // vida cheia
    int dano = 0, defesa = 0;    // até dormir, como os pratos
    float felicidade = 0.0f;
    Custo ganha;

    std::string efeito(const std::function<std::string(const std::string&)>& nomeDe) const;  // "+4 de dano até dormir"
};

struct TerraPovoDef {
    std::string povo;            // "" = a região não é de um povo
    int viagem = 60;             // minutos de estrada, para ir e para voltar
    glm::ivec2 chegada{0}, lider{0};
    int gente = 4;
    std::vector<glm::ivec2> pontos;              // por onde o povo passeia
    std::map<std::string, std::string> lideranca;            // primeira, guerra, frio, neutro, amigo e as respostas
    std::vector<std::string> historias;
    std::map<std::string, std::vector<std::string>> falas;   // guerra, frio, neutro, amigo
    LugarTerraDef lugar;

    const std::string& dizLider(const std::string& quando) const;
};

// Lança exceção se faltar um campo
void lerTerra(const nlohmann::json& j, TerraPovoDef& t);

}
