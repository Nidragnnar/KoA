#include "Game/Kingdom/Chamados.h"

#include <algorithm>

#include <nlohmann/json.hpp>

namespace koa {

const ChamadoDef* DadosChamados::chamado(const std::string& id) const {
    const auto it = std::ranges::find(chamados, id, &ChamadoDef::id);
    return it == chamados.end() ? nullptr : &*it;
}

const BrasaDef* DadosChamados::brasa(const std::string& regiao) const {
    const auto it = std::ranges::find(brasas, regiao, &BrasaDef::regiao);
    return it == brasas.end() ? nullptr : &*it;
}

const BrasaDef* DadosChamados::brasaDoInimigo(const std::string& tipo) const {
    const auto it = std::ranges::find(brasas, tipo, &BrasaDef::inimigo);
    return it == brasas.end() ? nullptr : &*it;
}

int EstadoChamado::contar(const std::string& qual) const {
    return static_cast<int>(std::ranges::count(feitos, qual, &ChamadoFeito::id));
}

bool EstadoChamado::fez(const std::string& qual, const std::string& alvoFeito) const {
    return std::ranges::any_of(feitos, [&](const ChamadoFeito& f) { return f.id == qual && f.alvo == alvoFeito; });
}

bool lerChamados(const nlohmann::json& j, DadosChamados& d, std::string* erro) {
    try {
        for (const auto& jc : j.at("chamados"))
            d.chamados.push_back({jc.at("id").get<std::string>(), jc.at("nome").get<std::string>(), jc.value("descricao", ""), jc.value("premio", ""),
                                  jc.value("facilita", ""), jc.value("vocacao", std::vector<std::string>{}), jc.value("finais", std::vector<std::string>{})});
        const auto& c = j.at("cacar");
        d.ecoFim = std::max(1, c.value("eco_fim", d.ecoFim));
        d.ouroCaca = c.value("ouro", d.ouroCaca);
        d.corrupcaoDepois = c.value("corrupcao", d.corrupcaoDepois);
        d.forca = c.value("forca", d.forca);
        d.vidaPorCaca = c.value("vida_por_caca", d.vidaPorCaca);
        d.vidaVocacao = c.value("vida_vocacao", d.vidaVocacao);
        for (const auto& a : c.at("alvos"))
            d.brasas.push_back({a.at("regiao").get<std::string>(), a.at("inimigo").get<std::string>(), {a.at("tile")[0].get<int>(), a.at("tile")[1].get<int>()}});
        const auto& o = j.at("obra");
        d.obras = o.at("obras").get<std::vector<std::string>>();
        d.espera = o.value("espera", d.espera);
        d.esperaVocacao = o.value("espera_vocacao", d.esperaVocacao);
        const auto& u = j.at("unir");
        d.relacao = u.value("relacao", d.relacao);
        d.povos = std::max(1, u.value("povos", d.povos));
        d.ganho = u.value("ganho", d.ganho);
        d.ganhoVocacao = u.value("ganho_vocacao", d.ganhoVocacao);
        d.rivalidade = u.value("rivalidade", d.rivalidade);
        d.intervalo = std::max(1, u.value("intervalo", d.intervalo));
        const auto custo = u.value("custo", nlohmann::json::object());  // variável: .items() de temporário quebra
        for (const auto& [r, q] : custo.items()) d.custoEmissario[r] = q.get<int>();
        const auto ef = u.value("efeitos", nlohmann::json::object());
        d.felicidade = ef.value("felicidade", 0.0f);
        d.seguranca = ef.value("seguranca", 0);
        d.ouroDia = ef.value("ouro_dia", 0);
    } catch (const std::exception& e) {
        if (erro) *erro = std::string("chamados.json: ") + e.what();
        return false;
    }
    return true;
}

bool temVocacao(const ChamadoDef& c, const std::vector<std::string>& tracos) {
    return std::ranges::any_of(tracos, [&](const std::string& t) { return std::ranges::find(c.vocacao, t) != c.vocacao.end(); });
}

std::vector<OpcaoChamado> melhoresChamados(const DadosChamados& d, std::vector<OpcaoChamado> possiveis, const std::vector<std::string>& tracos,
                                           const std::string& finalDaQueda, const EstadoChamado& e, bool obraPelaMetade) {
    auto pontos = [&](const OpcaoChamado& o) {
        const ChamadoDef* c = d.chamado(o.id);
        if (!c) return -100;
        int p = temVocacao(*c, tracos) ? 2 : 0;
        if (std::ranges::find(c->finais, finalDaQueda) != c->finais.end()) p += 1;
        if (o.id == "obra" && obraPelaMetade) p += 3;
        if (!e.feitos.empty() && e.feitos.back().id == o.id) p -= 2;
        return p;
    };
    std::ranges::stable_sort(possiveis, [&](const OpcaoChamado& a, const OpcaoChamado& b) { return pontos(a) > pontos(b); });
    if (possiveis.size() > 2) possiveis.resize(2);
    return possiveis;
}

}