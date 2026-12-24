#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "Game/Inventory/Inventory.h"

// Fase 21: a linhagem do herdeiro (Data/Kingdom/linhagem.json): casamento, filhos, traços, tutores e sucessão.
// O tempo corre como sempre; na sucessão o jogo salta alguns anos. Regras puras: o World guarda a família
namespace koa {

struct EfeitosTracos {
    int vida = 0, dano = 0, expedicao = 0, descobrir = 0;  // descobrir: pontos a mais na chance de pegar um desvio
    float felicidade = 0.0f, taxaMercado = 0.0f, consumo = 0.0f, devocaoNoite = 0.0f;

    EfeitosTracos& operator+=(const EfeitosTracos& o);
};

struct TracoLinhagem {
    std::string id, nome, descricao;
    EfeitosTracos efeitos;
    bool ruim = false;  // só vem por sorteio (sem tutor leal)
    std::string nomeF;  // 1.31.1: a forma no feminino ("" = igual)

    const std::string& nomeDe(bool mulher) const { return mulher && !nomeF.empty() ? nomeF : nome; }
};

// Com quem o herdeiro pode casar: um morador (npc) ou alguém de uma facção aliada (faccao + nome)
struct ConjugeDef {
    std::string npc, faccao, nome, traco;
    Custo dote;
    bool feminino = false;  // 1.31.1: só para quem vem de fora (o morador diz no npcs.json)
    std::string id() const { return npc.empty() ? faccao : npc; }
};

// 1.37: o destino de quem não herda a coroa e a disputa de quem foi esquecido
struct DadosIrmaos {
    float magoaInicial = 20.0f, magoaPreterido = 30.0f, magoaNoite = 2.0f, alivioNoite = 3.0f, magoaDisputa = 60.0f;
    int esperaTroca = 7;
    std::map<std::string, std::vector<std::string>> vocacoes;  // aldeia | esquadra | faccao | guilda → traços que ajudam
    float prosperidade = 1.5f, prosperidadeVocacao = 2.5f, comando = 0.25f, comandoVocacao = 0.4f;
    int tributo = 12, tributoVocacao = 18, tributoDias = 7;
    float relacaoMin = 20.0f, relacao = 15.0f, relacaoVocacao = 25.0f;
    Custo festa;
    int viagem = 8, diasFerido = 5, saque = 30;
    float chanceFerido = 0.2f, chanceReliquia = 0.2f, chanceReliquiaVocacao = 0.35f;
    Custo terras;
    float justica = 5.0f, pesoDoPovo = 0.2f, derrotaFelicidade = 12.0f, derrotaOuro = 0.2f, exilioFelicidade = 8.0f, exilioGenerosidade = 10.0f, adiarFelicidade = 3.0f;
    int derrotaOuroMax = 150;
};

struct DadosLinhagem {
    std::string fundadorNome = "Aren";
    std::vector<std::string> fundadorTracos;
    int amizadeMin = 700, gestacao = 7, entreFilhos = 14, filhosMax = 3, maioridade = 28, tutorLealdade = 40;
    int saltoAnos = 15, reinadoVelho = 120, reinadoMax = 168;
    float relacaoMin = 50.0f, saltoMemoria = 0.3f;
    Custo festa;
    std::vector<TracoLinhagem> tracos;
    std::vector<ConjugeDef> conjuges;
    std::map<std::string, std::string> tutores;                     // cargo do conselho → traço que ele ensina
    std::map<std::string, std::map<std::string, float>> reacoesTraco;  // traço → facção → mudança na relação
    DadosIrmaos irmaos;  // 1.37

    const TracoLinhagem* traco(const std::string& id) const;
    const ConjugeDef* conjuge(const std::string& id) const;  // pelo npc ou pela facção
};

bool lerLinhagem(const nlohmann::json& j, DadosLinhagem& d, std::string* erro);

// Um membro da família (o que vai para o save)
struct Membro {
    int id = 0;
    std::string nome;
    std::vector<std::string> tracos;
    int genitor = 0, outroGenitor = 0;  // quem reinava e o cônjuge dele (0 = fundador)
    int conjuge = 0;                     // id do cônjuge na família (0 = sem)
    std::string npc, faccao;             // o cônjuge que veio de fora: o morador ou a facção
    int nasceu = 0;                      // dia em que nasceu (0 = antes do jogo)
    int reinado = 0;                     // o reinado em que nasceu
    int reinou = 0;                      // número do reinado dele (0 = não reinou)
    bool vivo = true, adulto = true;
    std::string tutor;                   // cargo do conselho que educa (filhos)
    // 1.37: para quem não herdou a coroa
    std::string destino;                 // "aldeia:<id>" | "esquadra:<id>" | "faccao:<id>" | "guilda" | "exilio" | "" (nenhum)
    int desde = 0, proximo = 0;          // dia em que foi para lá; dia do próximo tributo ou da volta da estrada
    bool ferido = false;                 // voltou ferido da guilda
    float magoa = 0.0f;                  // 0..100: cresce sem destino
};

struct Linhagem {
    std::vector<Membro> membros;
    int atual = 0;              // quem reina
    int reinado = 1;            // quantos reinados já houve (1 = o primeiro)
    int inicioReinado = 1;      // dia em que o reinado atual começou
    int anosSaltados = 0;       // anos somados pelos saltos das sucessões
    int proximoId = 1;
    int proximoNascimento = 0;  // dia do próximo nascimento (0 = sem casamento)
    int disputa = 0;            // 1.37: quem contesta a coroa agora (0 = ninguém)

    Membro* membro(int id);
    const Membro* membro(int id) const;
    std::vector<const Membro*> filhosDe(int id) const;  // na ordem em que nasceram
};

EfeitosTracos efeitosDe(const DadosLinhagem& d, const std::vector<std::string>& tracos);
// Os dois traços de quem chega à maioridade: um herdado (de um dos genitores) e um do tutor leal (ou sorteado)
std::vector<std::string> tracosDaMaioridade(const DadosLinhagem& d, const std::vector<std::string>& genitor, const std::vector<std::string>& outro,
                                            const std::string& tracoDoTutor, uint32_t sorte);
std::string textoTracos(const DadosLinhagem& d, const std::vector<std::string>& tracos, bool mulher = false);  // "Valente, Sábio" (ou "Sábia")

}
