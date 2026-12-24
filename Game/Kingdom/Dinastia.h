#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "Game/Kingdom/Castelo.h"

// 1.38: o fim da dinastia (Data/Kingdom/dinastia.json): o livro da família e a herança que começa outra.
// Regras puras: o World monta as páginas e guarda o estado
namespace koa {

struct DadosDinastia {
    int chamados = 3;                           // quantos calam o eco e fecham o livro
    std::map<std::string, std::string> fechos;  // final da Queda → a última página
    std::vector<std::string> volta;             // a abertura da nova dinastia
    std::string voltaReliquia;
    std::set<std::string> naoLevar;             // relíquias que a história precisa achar de novo
};

bool lerDinastia(const nlohmann::json& j, DadosDinastia& d, std::string* erro);

// Uma casa que já reinou (o que a seguinte lembra dela)
struct DinastiaAntiga {
    std::string fundador, ultimo, final;
    int reinados = 1, dias = 1, anos = 1;
};

// O que vai para o save
struct EstadoDinastia {
    int numero = 1;
    std::string reliquia;  // a herança: vale desde o primeiro dia e não ocupa lugar na guilda
    std::vector<DinastiaAntiga> antes;
};

// O que passa de uma partida para a outra
struct Heranca {
    std::string nome;
    std::vector<std::string> tracos;
    std::string reliquia;
    bool purificada = false;
    Brasao brasao;
    bool brasaoCriado = false;
    int numero = 2;
    std::vector<DinastiaAntiga> antes;
};

// Uma página do livro: a capa, um reinado ou o fecho
struct PaginaHistoria {
    int rei = 0;  // id do membro (0 = capa ou fecho)
    std::string titulo, periodo;
    std::string chamado, alvo;  // o que cumpriu ("" = nenhum)
    std::vector<std::string> linhas;
};

}
