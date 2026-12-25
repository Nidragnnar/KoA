#include "Game/World/Terras.h"

#include <format>

#include <nlohmann/json.hpp>

namespace koa {

namespace {

glm::ivec2 tile(const nlohmann::json& j) { return {j.at(0).get<int>(), j.at(1).get<int>()}; }

}

std::string LugarTerraDef::efeito(const std::function<std::string(const std::string&)>& nomeDe) const {
    std::string t;
    auto junta = [&](const std::string& s) { t += (t.empty() ? "" : ", ") + s; };
    if (cura) junta("vida cheia");
    if (dano) junta(std::format("+{} de dano até dormir", dano));
    if (defesa) junta(std::format("+{} de defesa até dormir", defesa));
    if (felicidade != 0.0f) junta(std::format("{:+.0f} de felicidade", felicidade));
    for (const auto& [r, q] : ganha) junta(std::format("+{} de {}", q, nomeDe(r)));
    return t;
}

const std::string& TerraPovoDef::dizLider(const std::string& quando) const {
    static const std::string nada;
    const auto it = lideranca.find(quando);
    return it == lideranca.end() ? nada : it->second;
}

void lerTerra(const nlohmann::json& j, TerraPovoDef& t) {
    if (!j.contains("terra")) return;
    const auto& x = j["terra"];
    t.povo = x.at("povo").get<std::string>();
    t.viagem = std::max(0, x.value("viagem", t.viagem));
    t.chegada = tile(x.at("chegada"));
    t.lider = tile(x.at("lider"));
    t.gente = x.value("gente", t.gente);
    for (const auto& p : x.at("pontos")) t.pontos.push_back(tile(p));
    t.lideranca = x.at("lideranca").get<std::map<std::string, std::string>>();
    t.historias = x.at("historias").get<std::vector<std::string>>();
    t.falas = x.at("falas").get<std::map<std::string, std::vector<std::string>>>();
    const auto& l = x.at("lugar");
    t.lugar = {.tile = tile(l.at("tile")), .nome = l.at("nome").get<std::string>(), .texto = l.at("texto").get<std::string>(), .cura = l.value("cura", false),
               .dano = l.value("dano", 0), .defesa = l.value("defesa", 0), .felicidade = l.value("felicidade", 0.0f), .ganha = l.value("ganha", Custo{})};
}

}
