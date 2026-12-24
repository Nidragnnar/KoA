#pragma once
#include <map>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <nlohmann/json_fwd.hpp>

#include "Game/Inventory/Inventory.h"

// 1.36: o chamado do reinado (Data/Kingdom/chamados.json): depois da Coroa Eterna, cada reinado escolhe um objetivo.
// Regras puras: o World sabe da brasa, da obra e dos vizinhos
namespace koa {

struct ChamadoDef {
    std::string id, nome, descricao, premio, facilita;
    std::vector<std::string> vocacao, finais;  // traços e finais da Queda que puxam para ele
};

struct BrasaDef {
    std::string regiao, inimigo;
    glm::ivec2 tile{0};
};

struct DadosChamados {
    std::vector<ChamadoDef> chamados;
    // cacar
    std::vector<BrasaDef> brasas;
    int ecoFim = 3, ouroCaca = 200;
    float corrupcaoDepois = 5.0f, forca = 1.3f, vidaPorCaca = 0.2f, vidaVocacao = 0.8f;
    // obra
    std::vector<std::string> obras;
    int espera = 5, esperaVocacao = 3;
    // unir
    float relacao = 30.0f, ganho = 10.0f, ganhoVocacao = 15.0f, rivalidade = 0.5f;
    int intervalo = 2;
    int povos = 3;  // 1.39: quantos dos vizinhos precisam estar em paz com Valdren
    Custo custoEmissario;
    float felicidade = 0.0f;
    int seguranca = 0, ouroDia = 0;

    const ChamadoDef* chamado(const std::string& id) const;
    const BrasaDef* brasa(const std::string& regiao) const;
    const BrasaDef* brasaDoInimigo(const std::string& tipo) const;
};

bool lerChamados(const nlohmann::json& j, DadosChamados& d, std::string* erro);

struct ChamadoFeito {
    std::string id, alvo;
    int reinado = 1;
};

// O que vai para o save (calling.json)
struct EstadoChamado {
    std::string id, alvo;  // o do reinado atual ("" = ainda não escolheu); alvo = região ou obra
    int inicio = 0;        // dia em que foi aceito
    int proximo = 0;       // a partir deste dia dá para erguer a próxima etapa ou mandar outro emissário
    bool cumprido = false;
    int oferecido = 0;     // o reinado em que a escolha já se abriu sozinha
    std::vector<ChamadoFeito> feitos;

    int contar(const std::string& qual) const;
    bool fez(const std::string& qual, const std::string& alvoFeito) const;
};

struct OpcaoChamado {
    std::string id, alvo;
    bool operator==(const OpcaoChamado&) const = default;
};

bool temVocacao(const ChamadoDef& c, const std::vector<std::string>& tracos);
// Das opções possíveis, as duas que mais combinam com quem reina (empate: a ordem dos dados)
std::vector<OpcaoChamado> melhoresChamados(const DadosChamados& d, std::vector<OpcaoChamado> possiveis, const std::vector<std::string>& tracos,
                                           const std::string& finalDaQueda, const EstadoChamado& e, bool obraPelaMetade);

}