#pragma once
#include <map>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <nlohmann/json_fwd.hpp>

#include "Game/Inventory/Inventory.h"

// 1.39: o que os povos fazem entre si e com Valdren (Data/Kingdom/diplomacia.json): presentes, conflitos e os emissários
// que vêm à praça. Regras puras; o World guarda o estado e resolve os efeitos
namespace koa {

struct ConflitoDef {
    std::string id, a, b, nome, causa;
    float forca = 15.0f;  // contra o que a esquadra luta a cada noite
};

struct OpcaoVisita {
    std::string id, nome, acao, resposta;  // acao: "tratado", "suprimentos" ou ""
    Custo custo;
    float custoPovo = 0.0f;   // × o que o povo pede
    bool ofertaPovo = false;  // recebe o que o povo oferece
    float relacao = 0.0f, justica = 0.0f, generosidade = 0.0f, felicidade = 0.0f;
    int seguranca = 0;        // segurança mínima do reino para escolher
};

struct MotivoVisita {
    std::string id, quando;  // primeira, conflito, hostil, tratado, amigo ou sempre
    float sorte = 1.0f;      // a chance de este motivo valer quando cabe
    std::map<std::string, std::string> texto;  // povo → fala ("" = qualquer um)
    std::vector<OpcaoVisita> opcoes;

    const std::string& falaDe(const std::string& povo) const;
    const OpcaoVisita* opcao(const std::string& id) const;
};

struct DadosDiplomacia {
    Custo presente;
    float ganhoPresente = 6.0f;
    int intervaloPresente = 7;
    // conflitos
    int primeiro = 5, intervalo = 9, dura = 6;
    float sorte = 14.0f, vitoria = 30.0f, derrota = 8.0f, decide = 20.0f, prejuizo = 15.0f;
    Custo suprimentos;
    float balancaSuprimentos = 20.0f, relacaoSuprimentos = 4.0f, magoaSuprimentos = 4.0f;
    float relacaoApoio = 6.0f, magoaApoio = 8.0f;
    Custo mediar;
    float requerMediar = 10.0f, relacaoMediar = 8.0f, justicaMediar = 4.0f;
    float fimVenceu = 10.0f, fimPerdeu = 5.0f, fimContra = 5.0f;
    std::vector<ConflitoDef> conflitos;
    // visitas
    int aCada = 4, primeiraVisita = 2, chega = 420, sai = 1080;
    float ignorar = 2.0f;
    glm::ivec2 entrada{0}, lugar{0};
    std::vector<MotivoVisita> motivos;
    // 1.40: a visita à terra deles
    int partidaAte = 1080;         // a última hora para partir, em minutos
    float relacaoVisita = -50.0f;  // daqui para baixo não abrem a porta
    float ganhoConversa = 3.0f, presentePessoal = 10.0f, mediarPessoal = 0.5f;
    float requerBencao = 10.0f;
    int intervaloBencao = 7;

    const ConflitoDef* conflito(const std::string& id) const;
    const MotivoVisita* motivo(const std::string& id) const;
};

bool lerDiplomacia(const nlohmann::json& j, DadosDiplomacia& d, std::string* erro);

// O que vai para o save (factions.json)
struct EstadoConflito {
    std::string id;           // "" = todos em paz
    int inicio = 0, fim = 0;  // dias
    float balanca = 0.0f;     // 100 = vence o lado a; -100 = vence o b
    std::string apoio;        // o povo que Valdren ajuda ("" = nenhum)
    int suprimentosDia = 0;   // o último dia em que mandou suprimentos
};

struct EstadoVisita {
    std::string povo, motivo;
    int dia = 0;
    bool ouvida = false;
};

struct EstadoDiplomacia {
    EstadoConflito conflito;
    std::string ultimoConflito;
    int proximoConflito = 0;  // dia (0 = ainda não marcado)
    EstadoVisita visita;
    int proximaVisita = 0;
    std::map<std::string, int> ultimaVisita;   // povo → o dia em que veio
    std::map<std::string, int> presenteDia;    // povo → o dia do último presente
    std::map<std::string, int> conversaDia;    // 1.40: povo → o dia da última história de quem lidera
    std::map<std::string, int> bencaoDia;      // 1.40: povo → o dia da última bênção
};

}
