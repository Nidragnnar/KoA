#include "Game/Kingdom/Dinastia.h"

#include <algorithm>

#include <nlohmann/json.hpp>

namespace koa {

bool lerDinastia(const nlohmann::json& j, DadosDinastia& d, std::string* erro) {
    try {
        d.chamados = std::max(1, j.value("chamados", d.chamados));
        d.fechos = j.at("fechos").get<std::map<std::string, std::string>>();
        d.volta = j.at("volta").get<std::vector<std::string>>();
        d.voltaReliquia = j.value("volta_reliquia", "");
        d.naoLevar = j.value("nao_levar", std::set<std::string>{});
        return true;
    } catch (const std::exception& e) {
        if (erro) *erro = std::string("dinastia.json: ") + e.what();
        return false;
    }
}

}
