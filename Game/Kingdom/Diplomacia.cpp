#include "Game/Kingdom/Diplomacia.h"

#include <algorithm>

#include <nlohmann/json.hpp>

namespace koa {

const std::string& MotivoVisita::falaDe(const std::string& povo) const {
    static const std::string nada;
    if (const auto it = texto.find(povo); it != texto.end()) return it->second;
    const auto geral = texto.find("");
    return geral == texto.end() ? nada : geral->second;
}

const OpcaoVisita* MotivoVisita::opcao(const std::string& qual) const {
    const auto it = std::ranges::find(opcoes, qual, &OpcaoVisita::id);
    return it == opcoes.end() ? nullptr : &*it;
}

const ConflitoDef* DadosDiplomacia::conflito(const std::string& id) const {
    const auto it = std::ranges::find(conflitos, id, &ConflitoDef::id);
    return it == conflitos.end() ? nullptr : &*it;
}

const MotivoVisita* DadosDiplomacia::motivo(const std::string& id) const {
    const auto it = std::ranges::find(motivos, id, &MotivoVisita::id);
    return it == motivos.end() ? nullptr : &*it;
}

bool lerDiplomacia(const nlohmann::json& j, DadosDiplomacia& d, std::string* erro) {
    try {
        const auto& p = j.at("presente");
        d.presente = p.at("custo").get<Custo>();
        d.ganhoPresente = p.value("ganho", d.ganhoPresente);
        d.intervaloPresente = p.value("intervalo", d.intervaloPresente);
        const auto& c = j.at("conflitos");
        d.primeiro = c.value("primeiro", d.primeiro);
        d.intervalo = c.value("intervalo", d.intervalo);
        d.dura = std::max(1, c.value("dura", d.dura));
        d.sorte = c.value("sorte", d.sorte);
        d.vitoria = c.value("vitoria", d.vitoria);
        d.derrota = c.value("derrota", d.derrota);
        d.decide = c.value("decide", d.decide);
        d.prejuizo = c.value("prejuizo", d.prejuizo);
        const auto& s = c.at("suprimentos");
        d.suprimentos = s.at("custo").get<Custo>();
        d.balancaSuprimentos = s.value("balanca", d.balancaSuprimentos);
        d.relacaoSuprimentos = s.value("relacao", d.relacaoSuprimentos);
        d.magoaSuprimentos = s.value("magoa", d.magoaSuprimentos);
        d.relacaoApoio = c.at("apoio").value("relacao", d.relacaoApoio);
        d.magoaApoio = c.at("apoio").value("magoa", d.magoaApoio);
        const auto& m = c.at("mediar");
        d.mediar = m.at("custo").get<Custo>();
        d.requerMediar = m.value("requer", d.requerMediar);
        d.relacaoMediar = m.value("relacao", d.relacaoMediar);
        d.justicaMediar = m.value("justica", d.justicaMediar);
        d.fimVenceu = c.at("fim").value("venceu", d.fimVenceu);
        d.fimPerdeu = c.at("fim").value("perdeu", d.fimPerdeu);
        d.fimContra = c.at("fim").value("contra", d.fimContra);
        for (const auto& x : c.at("lista"))
            d.conflitos.push_back({x.at("id").get<std::string>(), x.at("a").get<std::string>(), x.at("b").get<std::string>(), x.at("nome").get<std::string>(),
                                   x.value("causa", ""), x.value("forca", 15.0f)});
        const auto& v = j.at("visitas");
        d.aCada = std::max(1, v.value("a_cada", d.aCada));
        d.primeiraVisita = v.value("primeira", d.primeiraVisita);
        d.chega = v.value("chega", d.chega);
        d.sai = v.value("sai", d.sai);
        d.ignorar = v.value("ignorar", d.ignorar);
        d.entrada = {v.at("entrada")[0].get<int>(), v.at("entrada")[1].get<int>()};
        d.lugar = {v.at("lugar")[0].get<int>(), v.at("lugar")[1].get<int>()};
        for (const auto& x : v.at("motivos")) {
            MotivoVisita mv;
            mv.id = x.at("id").get<std::string>();
            mv.quando = x.at("quando").get<std::string>();
            mv.sorte = x.value("sorte", 1.0f);
            if (x.at("texto").is_string()) mv.texto[""] = x["texto"].get<std::string>();
            else mv.texto = x["texto"].get<std::map<std::string, std::string>>();
            for (const auto& o : x.at("opcoes"))
                mv.opcoes.push_back({.id = o.at("id").get<std::string>(), .nome = o.at("nome").get<std::string>(), .acao = o.value("acao", ""), .resposta = o.value("resposta", ""),
                                     .custo = o.value("custo", Custo{}), .custoPovo = o.value("custo_povo", 0.0f), .ofertaPovo = o.value("oferta_povo", false),
                                     .relacao = o.value("relacao", 0.0f), .justica = o.value("justica", 0.0f), .generosidade = o.value("generosidade", 0.0f),
                                     .felicidade = o.value("felicidade", 0.0f), .seguranca = o.value("seguranca", 0)});
            d.motivos.push_back(std::move(mv));
        }
        const auto& t = j.at("terras");
        d.partidaAte = t.value("partida_ate", d.partidaAte);
        d.relacaoVisita = t.value("relacao_minima", d.relacaoVisita);
        d.ganhoConversa = t.value("conversa", d.ganhoConversa);
        d.presentePessoal = t.value("presente", d.presentePessoal);
        d.mediarPessoal = t.value("mediar", d.mediarPessoal);
        d.requerBencao = t.at("bencao").value("requer", d.requerBencao);
        d.intervaloBencao = t.at("bencao").value("intervalo", d.intervaloBencao);
    } catch (const std::exception& e) {
        if (erro) *erro = std::string("diplomacia.json: ") + e.what();
        return false;
    }
    return true;
}

}
