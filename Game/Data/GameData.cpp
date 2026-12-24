#include "Game/Data/GameData.h"

#include <functional>

#include <algorithm>

#include <nlohmann/json.hpp>

#include "Engine/Platform/FileSystem.h"

namespace koa {

const NivelConstrucao* BuildingDef::nivel(int n) const {
    for (const auto& nv : niveis)
        if (nv.nivel == n) return &nv;
    return nullptr;
}

std::string GameData::nomeRecurso(const std::string& id) const {
    if (const auto it = recursos.find(id); it != recursos.end()) return it->second.nome;
    if (const auto it = cotidiano.itens.find(id); it != cotidiano.itens.end()) return it->second;  // fase 15: sementes, peixes, pratos
    return id;
}

bool GameData::lerJson(const nlohmann::json& jr, const nlohmann::json& jc, std::string* erro) {
    try {
        for (const auto& [id, r] : jr.at("recursos").items())
            recursos[id] = {id, r.value("nome", id), r.value("icone", "icone_" + id)};
        for (const auto& c : jc.at("construcoes")) {
            BuildingDef d;
            d.id = c.at("id").get<std::string>();
            d.aparencia = c.value("aparencia", d.id);
            d.construivel = c.value("construivel", false);
            d.limite = c.value("limite", 0);
            if (c.contains("tamanho")) d.tamanho = {c["tamanho"][0].get<int>(), c["tamanho"][1].get<int>()};
            d.requer = c.value("requer", "");
            d.requerTexto = c.value("requer_texto", "");
            d.monumento = c.value("monumento", false);
            d.funcao = c.value("funcao", "");
            d.ruinas = c.value("ruinas", false);
            d.contaComoObra = c.value("conta_como_obra", true);
            d.acoes = c.value("acoes", std::vector<std::string>{});
            if (c.contains("luzes"))
            for (const auto& [nv, pontos] : c["luzes"].items())
                for (const auto& p : pontos) d.luzes[std::stoi(nv)].push_back({p.at(0).get<float>(), p.at(1).get<float>()});
        if (c.contains("fumaca"))
                for (const auto& [nv, ponto] : c["fumaca"].items()) d.fumaca[std::stoi(nv)] = {ponto.at(0).get<float>(), ponto.at(1).get<float>()};
            for (const auto& n : c.at("niveis")) {
                NivelConstrucao nv;
                nv.nivel = n.at("nivel").get<int>();
                nv.nome = n.value("nome", d.id);
                nv.descricao = n.value("descricao", "");
                nv.requer = n.value("requer", "");  // fase 16: marco que libera este nível
                nv.requerTexto = n.value("requer_texto", "");
                if (n.contains("custo"))
                    for (const auto& [rid, q] : n["custo"].items()) nv.custo[rid] = q.get<int>();
                if (n.contains("efeitos"))
                    for (const auto& [ef, v] : n["efeitos"].items()) nv.efeitos[ef] = v.get<float>();
                d.niveis.push_back(std::move(nv));
            }
            std::ranges::sort(d.niveis, {}, &NivelConstrucao::nivel);
            if (d.niveis.empty()) throw std::runtime_error("construção sem níveis: " + d.id);
            ordemConstrucoes.push_back(d.id);
            construcoes[d.id] = std::move(d);
        }
    } catch (const std::exception& ex) {
        if (erro) *erro = ex.what();
        return false;
    }
    return true;
}

bool GameData::carregar(const std::filesystem::path& pasta, std::string* erro) {
    const auto r = ke::fs::lerTexto(pasta / "Items/recursos.json");
    const auto c = ke::fs::lerTexto(pasta / "Buildings/construcoes.json");
    if (!r || !c) {
        if (erro) *erro = "arquivos de dados ausentes em " + pasta.string();
        return false;
    }
    const auto jr = nlohmann::json::parse(*r, nullptr, false);
    const auto jc = nlohmann::json::parse(*c, nullptr, false);
    if (jr.is_discarded() || jc.is_discarded()) {
        if (erro) *erro = "JSON inválido em Data/";
        return false;
    }
    if (!lerJson(jr, jc, erro)) return false;
    const auto n = ke::fs::lerTexto(pasta / "NPCs/npcs.json");
    const auto d = ke::fs::lerTexto(pasta / "Dialogues/dialogos.json");
    if (!n || !d) {
        if (erro) *erro = "Data/NPCs/npcs.json ou Data/Dialogues/dialogos.json ausente";
        return false;
    }
    const auto jn = nlohmann::json::parse(*n, nullptr, false);
    const auto jd = nlohmann::json::parse(*d, nullptr, false);
    if (jn.is_discarded() || jd.is_discarded()) {
        if (erro) *erro = "JSON inválido em Data/NPCs ou Data/Dialogues";
        return false;
    }
    if (!lerNpcs(jn, jd, npcs, erro)) return false;
    nlohmann::json jc3[3];
    const char* arquivos[3] = {"Enemies/inimigos.json", "Items/equipamentos.json", "Quests/missoes.json"};
    for (int i = 0; i < 3; ++i) {
        const auto t = ke::fs::lerTexto(pasta / arquivos[i]);
        jc3[i] = t ? nlohmann::json::parse(*t, nullptr, false) : nlohmann::json();
        if (!t || jc3[i].is_discarded()) {
            if (erro) *erro = std::string("Data/") + arquivos[i] + " ausente ou inválido";
            return false;
        }
    }
    if (!lerCombate(jc3[0], jc3[1], jc3[2], inimigos, equipamentos, ordemEquipamentos, missoes, erro)) return false;
    // Fase 9: Crônicas, títulos e pistas
    nlohmann::json jl[3];
    const char* arquivosLore[3] = {"Lore/cronicas.json", "Lore/titulos.json", "Lore/pistas.json"};
    for (int i = 0; i < 3; ++i) {
        const auto t = ke::fs::lerTexto(pasta / arquivosLore[i]);
        jl[i] = t ? nlohmann::json::parse(*t, nullptr, false) : nlohmann::json();
        if (!t || jl[i].is_discarded()) {
            if (erro) *erro = std::string("Data/") + arquivosLore[i] + " ausente ou inválido";
            return false;
        }
    }
    if (!lerLore(jl[0], jl[1], jl[2], lore, erro)) return false;
    // Fase 10: estações, acontecimentos e festival
    const auto te = ke::fs::lerTexto(pasta / "World/estacoes.json");
    const auto je = te ? nlohmann::json::parse(*te, nullptr, false) : nlohmann::json();
    if (!te || je.is_discarded()) {
        if (erro) *erro = "Data/World/estacoes.json ausente ou inválido";
        return false;
    }
    if (!lerEstacoes(je, estacoes, erro)) return false;
    // Fase 11: o que o herdeiro decide quando um chefe se rende
    const auto tx = ke::fs::lerTexto(pasta / "Lore/escolhas.json");
    const auto jx = tx ? nlohmann::json::parse(*tx, nullptr, false) : nlohmann::json();
    if (!tx || jx.is_discarded()) {
        if (erro) *erro = "Data/Lore/escolhas.json ausente ou inválido";
        return false;
    }
    if (!lerEscolhas(jx, escolhas, erro)) return false;
    for (const auto& [id, ini] : inimigos)
        if (!ini.escolha.empty() && !escolhas.contains(ini.escolha)) {
            if (erro) *erro = "inimigo " + id + " usa escolha inexistente: " + ini.escolha;
            return false;
        }
    for (const auto& [id, e] : escolhas)
        for (const auto& o : e.opcoes)
            if (!o.item.empty() && !equipamentos.contains(o.item)) {
                if (erro) *erro = "escolha " + id + " dá item inexistente: " + o.item;
                return false;
            }
    // Fase 12: o Conselho Real
    const auto tc = ke::fs::lerTexto(pasta / "Kingdom/conselho.json");
    const auto jcs = tc ? nlohmann::json::parse(*tc, nullptr, false) : nlohmann::json();
    if (!tc || jcs.is_discarded()) {
        if (erro) *erro = "Data/Kingdom/conselho.json ausente ou inválido";
        return false;
    }
    if (!lerConselho(jcs, conselho, erro)) return false;
    for (const auto& cargo : conselho.cargos)
        for (const auto& [npc, apt] : cargo.aptidao)
            if (!npcs.contains(npc)) {
                if (erro) *erro = "cargo " + cargo.id + " cita morador inexistente: " + npc;
                return false;
            }
    for (const auto& dec : conselho.decisoes)
        for (const auto& o : dec.opcoes)
            for (const auto& [npc, valor] : o.efeitos.amizade)
                if (!npcs.contains(npc)) {
                    if (erro) *erro = "decisão " + dec.id + " cita morador inexistente: " + npc;
                    return false;
                }
    // Fase 13: hordas e defesa
    const auto tdef = ke::fs::lerTexto(pasta / "Kingdom/defesa.json");
    const auto jdef = tdef ? nlohmann::json::parse(*tdef, nullptr, false) : nlohmann::json();
    if (!tdef || jdef.is_discarded()) {
        if (erro) *erro = "Data/Kingdom/defesa.json ausente ou inválido";
        return false;
    }
    if (!lerDefesa(jdef, defesa, erro)) return false;
    for (const auto& [tipo, pontos] : defesa.custo)
        if (!inimigos.contains(tipo)) {
            if (erro) *erro = "horda usa criatura inexistente: " + tipo;
            return false;
        }
    // Fase 18: o povo com nome e o clima
    for (const auto& [arq, ler] : std::initializer_list<std::pair<const char*, std::function<bool(const nlohmann::json&)>>>{
             {"NPCs/povo.json", [&](const nlohmann::json& jj) { return lerPovo(jj, povo, erro); }},
             {"World/clima.json", [&](const nlohmann::json& jj) { return lerClima(jj, clima, erro); }},
             {"Kingdom/faccoes.json", [&](const nlohmann::json& jj) { return lerFaccoes(jj, faccoes, erro); }},
             {"Kingdom/mercado.json", [&](const nlohmann::json& jj) { return lerMercado(jj, mercado, erro); }},
             {"Kingdom/linhagem.json", [&](const nlohmann::json& jj) { return lerLinhagem(jj, linhagem, erro); }},
             {"World/mundo.json", [&](const nlohmann::json& jj) { return lerMundo(jj, mundo, erro); }},
             {"Kingdom/guarda.json", [&](const nlohmann::json& jj) { return lerGuarda(jj, guarda, erro); }},
             {"Kingdom/coroa_eterna.json", [&](const nlohmann::json& jj) { return lerCoroa(jj, coroa, erro); }},
             {"Kingdom/chamados.json", [&](const nlohmann::json& jj) { return lerChamados(jj, chamados, erro); }},
             {"Kingdom/dinastia.json", [&](const nlohmann::json& jj) { return lerDinastia(jj, dinastia, erro); }},
             {"Kingdom/diplomacia.json", [&](const nlohmann::json& jj) { return lerDiplomacia(jj, diplomacia, erro); }}}) {
        const auto texto = ke::fs::lerTexto(pasta / arq);
        const auto jj = texto ? nlohmann::json::parse(*texto, nullptr, false) : nlohmann::json();
        if (!texto || jj.is_discarded()) {
            if (erro) *erro = std::string("Data/") + arq + " ausente ou inválido";
            return false;
        }
        if (!ler(jj)) return false;
    }
    for (const MissaoDef& m : missoes)
        if (!m.faccao.empty() && !faccoes.faccao(m.faccao)) {
            if (erro) *erro = "missão " + m.id + " de facção desconhecida: " + m.faccao;
            return false;
        }
    // Fase 21: cônjuges e tutores que existem (morador, facção, cargo)
    for (const ConjugeDef& cj : linhagem.conjuges)
        if ((!cj.npc.empty() && !npcs.contains(cj.npc)) || (!cj.faccao.empty() && !faccoes.faccao(cj.faccao))) {
            if (erro) *erro = "linhagem: cônjuge desconhecido: " + cj.id();
            return false;
        }
    // 1.36: a brasa é uma criatura que existe, e a grande obra, uma construção que existe
    for (const BrasaDef& b : chamados.brasas)
        if (!inimigos.contains(b.inimigo)) {
            if (erro) *erro = "chamados: criatura desconhecida: " + b.inimigo;
            return false;
        }
    for (const std::string& o : chamados.obras)
        if (!construcoes.contains(o)) {
            if (erro) *erro = "chamados: construção desconhecida: " + o;
            return false;
        }
    // 1.39: conflitos entre povos que existem
    for (const ConflitoDef& cf : diplomacia.conflitos)
        if (!faccoes.faccao(cf.a) || !faccoes.faccao(cf.b) || cf.a == cf.b) {
            if (erro) *erro = "diplomacia: conflito com povo desconhecido: " + cf.id;
            return false;
        }
    // Mundo vivo: aldeias de facções que existem
    for (const AldeiaDef& al : mundo.aldeias)
        if (!al.faccao.empty() && !faccoes.faccao(al.faccao)) {
            if (erro) *erro = "mundo: aldeia de facção desconhecida: " + al.id;
            return false;
        }
    for (const auto& [cargo, t] : linhagem.tutores)
        if (std::ranges::none_of(conselho.cargos, [&](const CargoDef& x) { return x.id == cargo; })) {
            if (erro) *erro = "linhagem: tutor de cargo desconhecido: " + cargo;
            return false;
        }
    for (const ProfissaoDef& p : povo.profissoes)
        if (!p.requer.empty() && !construcoes.contains(p.requer)) {
            if (erro) *erro = "profissão " + p.id + " pede construção inexistente: " + p.requer;
            return false;
        }
    for (const DesejoDef& des : povo.desejos)
        if (des.condicao.tipo == "obra" && !construcoes.contains(des.condicao.alvo)) {
            if (erro) *erro = "desejo " + des.id + " pede construção inexistente: " + des.condicao.alvo;
            return false;
        }
    // Fase 16: castelo, alas e brasão
    const auto tcas = ke::fs::lerTexto(pasta / "Kingdom/castelo.json");
    const auto jcas = tcas ? nlohmann::json::parse(*tcas, nullptr, false) : nlohmann::json();
    if (!tcas || jcas.is_discarded()) {
        if (erro) *erro = "Data/Kingdom/castelo.json ausente ou inválido";
        return false;
    }
    if (!lerCastelo(jcas, castelo, erro)) return false;
    for (const AlaDef& a : castelo.alas)
        for (const auto& [rec, q] : a.custo)
            if (!recursos.contains(rec)) {
                if (erro) *erro = "ala " + a.id + " custa recurso inexistente: " + rec;
                return false;
            }
    if (!construcoes.contains("castelo")) {
        if (erro) *erro = "construcoes.json sem o castelo";
        return false;
    }
    // Fase 14: guilda, expedições e relíquias
    const auto tg = ke::fs::lerTexto(pasta / "Kingdom/guilda.json");
    const auto jg = tg ? nlohmann::json::parse(*tg, nullptr, false) : nlohmann::json();
    if (!tg || jg.is_discarded()) {
        if (erro) *erro = "Data/Kingdom/guilda.json ausente ou inválido";
        return false;
    }
    if (!lerGuilda(jg, guilda, erro)) return false;
    for (const auto& dest : guilda.destinos)
        for (const auto& [rec, faixa] : dest.ganhos)
            if (!recursos.contains(rec)) {
                if (erro) *erro = "destino " + dest.id + " rende recurso inexistente: " + rec;
                return false;
            }
    // Fase 15: vida cotidiana
    const auto tv = ke::fs::lerTexto(pasta / "World/vida.json");
    const auto jv = tv ? nlohmann::json::parse(*tv, nullptr, false) : nlohmann::json();
    if (!tv || jv.is_discarded()) {
        if (erro) *erro = "Data/World/vida.json ausente ou inválido";
        return false;
    }
    if (!lerCotidiano(jv, cotidiano, erro)) return false;
    // Todo item citado precisa ter nome (é o que a interface mostra)
    auto conhecido = [&](const std::string& id) { return recursos.contains(id) || cotidiano.itens.contains(id); };
    // Fase 20: só se negocia o que o jogo conhece (recurso ou item da vida cotidiana)
    for (const BemDef& b : mercado.bens)
        if (!recursos.contains(b.id) && !cotidiano.itens.contains(b.id)) {
            if (erro) *erro = "mercado: bem desconhecido: " + b.id;
            return false;
        }
    std::vector<std::string> citados;
    for (const auto& cul : cotidiano.culturas) citados.push_back(cul.semente), citados.push_back(cul.id);
    for (const auto& p : cotidiano.peixes) citados.push_back(p.id);
    for (const auto& [b, a] : cotidiano.animais) citados.push_back(a.produto);
    for (const auto& rec : cotidiano.receitas) {
        citados.push_back(rec.id);
        for (const auto& [item, q] : rec.ingredientes) citados.push_back(item);
    }
    for (const auto& [npc, lista] : cotidiano.presentes) {
        if (!npcs.contains(npc)) {
            if (erro) *erro = "presentes para morador inexistente: " + npc;
            return false;
        }
        for (const auto& item : lista) citados.push_back(item);
    }
    for (const auto& id : citados)
        if (!conhecido(id)) {
            if (erro) *erro = "vida.json cita item sem nome: " + id;
            return false;
        }
    return true;
}

}
