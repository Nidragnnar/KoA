// 1.40: as terras dos povos, para visitar a pé: a viagem, quem lidera, quem passa, a bênção; save v23
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <queue>
#include <set>

#include <glm/geometric.hpp>

#include "Game/Exploration/Components.h"
#include "Game/Save/SaveSystem.h"
#include "Game/World/World.h"

using namespace koa;

namespace {

constexpr int LADO = 16;
const char* const POVOS[] = {"elfos", "tribos", "anoes", "ordem", "culto"};

const GameData& dados() {
    static const GameData d = [] {
        GameData g;
        std::string erro;
        EXPECT_TRUE(g.carregar(PASTA_DATA, &erro)) << erro;
        return g;
    }();
    return d;
}

World comEstrada() {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 2000);
    w.inventario.definir("cristal", 50);
    w.visitadas.insert("floresta");
    w.marcar("missao:limpar_estrada", "", true);
    w.relogio.minutos = 9 * 60;
    w.diplomacia.proximaVisita = 999;
    return w;
}

World na(const std::string& povo, float relacao = 0.0f) {
    World w = comEstrada();
    w.mudarRelacao(povo, relacao - w.relacaoCom(povo));
    EXPECT_TRUE(w.viajar(povo)) << povo << ": " << w.podeViajar(povo);
    return w;
}

// Os tiles aonde se chega a pé, com o corpo do herói (os mesmos colisores do jogo)
std::set<std::pair<int, int>> alcance(World& w, glm::ivec2 de) {
    std::set<std::pair<int, int>> fechados, vistos;
    for (auto [e, p, c] : w.reg.view<const Posicao, const Colisor>().each()) {
        const glm::vec2 a = p.v + c.desloc - c.meia, b = p.v + c.desloc + c.meia;
        for (int y = static_cast<int>(a.y) / LADO; y <= static_cast<int>(b.y - 0.01f) / LADO; ++y)
            for (int x = static_cast<int>(a.x) / LADO; x <= static_cast<int>(b.x - 0.01f) / LADO; ++x) fechados.insert({x, y});
    }
    auto livre = [&](int x, int y) { return w.mapa.dentro(x, y) && !w.mapa.em(x, y).solido && !fechados.contains({x, y}); };
    std::queue<std::pair<int, int>> fila;
    if (livre(de.x, de.y)) fila.push({de.x, de.y}), vistos.insert({de.x, de.y});
    while (!fila.empty()) {
        const auto [x, y] = fila.front();
        fila.pop();
        for (const auto& [a, b] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
            if (livre(x + a, y + b) && vistos.insert({x + a, y + b}).second) fila.push({x + a, y + b});
    }
    return vistos;
}

const OpcaoAudiencia* opcao(const Audiencia& a, const std::string& id) {
    const auto it = std::ranges::find(a.opcoes, id, &OpcaoAudiencia::id);
    return it == a.opcoes.end() ? nullptr : &*it;
}

}

TEST(Visitas, CadaPovoTemASuaTerraComTudoEscrito) {
    const World w = comEstrada();
    for (const char* p : POVOS) {
        SCOPED_TRACE(p);
        const std::string id = w.regiaoDoPovo(p);
        ASSERT_FALSE(id.empty());
        const TerraPovoDef& t = w.regioes.at(id).terra;
        EXPECT_GE(t.viagem, 30);
        EXPECT_GE(t.gente, 4);
        EXPECT_EQ(t.historias.size(), 3u);
        for (const char* q : {"primeira", "volta", "guerra", "frio", "neutro", "amigo", "presente", "tratado", "mediar", "adeus"}) EXPECT_FALSE(t.dizLider(q).empty()) << q;
        for (const char* h : {"guerra", "frio", "neutro", "amigo"}) {
            ASSERT_TRUE(t.falas.contains(h)) << h;
            EXPECT_GE(t.falas.at(h).size(), 3u) << h;
        }
        EXPECT_FALSE(t.lugar.nome.empty());
        EXPECT_FALSE(t.lugar.efeito([](const std::string& r) { return dados().nomeRecurso(r); }).empty());
    }
}

TEST(Visitas, SeAndaDaChegadaATudo) {
    for (const char* p : POVOS) {
        SCOPED_TRACE(p);
        World w = na(p);
        const TerraPovoDef& t = *w.terraAtual();
        const auto a = alcance(w, t.chegada);
        for (const auto& q : t.pontos) EXPECT_TRUE(a.contains({q.x, q.y})) << q.x << "," << q.y;
        auto perto = [&](glm::ivec2 q) {
            for (int y = 0; y <= 1; ++y)
                for (int x = -1; x <= 1; ++x)
                    if (a.contains({q.x + x, q.y + y})) return true;
            return false;
        };
        EXPECT_TRUE(perto(t.lider)) << "quem lidera";
        EXPECT_TRUE(perto(t.lugar.tile)) << t.lugar.nome;
        for (int x = 20; x < 24; ++x) EXPECT_TRUE(a.contains({x, 29})) << "a saída, " << x;
    }
}

TEST(Visitas, NadaSeColheNaTerraAlheia) {
    for (const char* p : POVOS) {
        World w = na(p);
        EXPECT_EQ(w.reg.view<Coletavel>().size(), 0u) << p;
        EXPECT_GT(w.reg.view<Visual>().size(), 30u) << p;
    }
}

TEST(Visitas, AViagemTemHoraELeva) {
    World w = comEstrada();
    const int leva = w.regioes.at(w.regiaoDoPovo("tribos")).terra.viagem;
    ASSERT_TRUE(w.viajar("tribos"));
    EXPECT_FLOAT_EQ(w.relogio.minutos, 9 * 60.0f + leva);
    EXPECT_EQ(w.regiaoAtual, "terra_tribos");
    EXPECT_NE(w.podeViajar("elfos"), "") << "só se parte de Valdren";
    w.relogio.minutos = 25 * 60;
    w.passarNaEstrada(120);
    EXPECT_LT(w.relogio.minutos, Relogio::FIM_DIA) << "a volta não faz desmaiar";
    World tarde = comEstrada();
    tarde.relogio.minutos = static_cast<float>(dados().diplomacia.partidaAte);
    EXPECT_FALSE(tarde.viajar("elfos"));
    World inimigo = comEstrada();
    inimigo.mudarRelacao("culto", -100.0f - inimigo.relacaoCom("culto"));
    EXPECT_FALSE(inimigo.viajar("culto"));
    World horda = comEstrada();
    horda.hordaDia = horda.relogio.dia;
    EXPECT_FALSE(horda.viajar("elfos"));
}

TEST(Visitas, AOrdemDeViagemFicaNoMapa) {
    World w = comEstrada();
    const auto ordens = w.ordensEm("povo:anoes");
    const auto it = std::ranges::find(ordens, "visitar", &World::OrdemMapa::acao);
    ASSERT_NE(it, ordens.end());
    EXPECT_TRUE(w.cumprirOrdem(*it, "povo:anoes"));
    EXPECT_EQ(w.regiaoAtual, "terra_anoes");
}

TEST(Visitas, PelaSaidaSeVoltaAValdren) {
    for (const char* p : POVOS) {
        SCOPED_TRACE(p);
        World w = na(p);
        const float antes = w.relogio.minutos;
        w.jogador.pos = {21 * LADO + 8.0f, 28 * LADO + 8.0f};
        EntradaMundo in;
        in.mover = {0.0f, 1.0f};
        for (int k = 0; k < 180 && !w.noVilarejo(); ++k) w.passo(1.0f / 60.0f, in);
        ASSERT_TRUE(w.noVilarejo());
        EXPECT_GE(w.relogio.minutos, antes + w.regioes.at(w.regiaoDoPovo(p)).terra.viagem);
        const glm::ivec2 t = glm::ivec2(w.jogador.pos) / LADO;
        EXPECT_GT(alcance(w, t).size(), 500u) << "chega num lugar aberto";
    }
}

TEST(Visitas, AConversaComQuemLidera) {
    World w = na("elfos", 5.0f);
    const Audiencia a = w.audienciaDoLider();
    EXPECT_EQ(a.povo, "elfos");
    EXPECT_TRUE(a.lider);
    ASSERT_TRUE(opcao(a, "historia") && opcao(a, "presente") && opcao(a, "adeus"));
    EXPECT_EQ(opcao(a, "mediar"), nullptr) << "sem guerra não há o que mediar";
    const std::string primeira = w.responderAoLider("historia");
    EXPECT_FALSE(primeira.empty());
    EXPECT_FLOAT_EQ(w.relacaoCom("elfos"), 5.0f + dados().diplomacia.ganhoConversa);
    EXPECT_EQ(w.responderAoLider("historia"), "") << "uma por dia";
    ++w.relogio.dia;
    EXPECT_NE(w.responderAoLider("historia"), primeira) << "no dia seguinte, outra";
    const float r = w.relacaoCom("elfos");
    EXPECT_FALSE(w.responderAoLider("presente").empty());
    EXPECT_FLOAT_EQ(w.relacaoCom("elfos"), r + dados().diplomacia.presentePessoal);
    EXPECT_NE(w.podeAgirNoPovo("presente", "elfos"), "") << "conta no presente da semana";
    EXPECT_NE(w.audienciaDoLider().texto, a.texto) << "já se conhecem";
}

TEST(Visitas, NaGuerraSeMedeiaPelaMetade) {
    World w = comEstrada();
    w.mudarRelacao("elfos", 30.0f - w.relacaoCom("elfos"));
    w.mudarRelacao("anoes", 30.0f - w.relacaoCom("anoes"));
    w.diplomacia.conflito = {"bosque", w.relogio.dia, w.relogio.dia + dados().diplomacia.dura, 0.0f, "", 0};
    ASSERT_TRUE(w.viajar("elfos"));
    EXPECT_EQ(w.humorDoPovo("elfos"), "guerra");
    const Audiencia a = w.audienciaDoLider();
    ASSERT_NE(opcao(a, "mediar"), nullptr);
    const int ouro = w.inventario.quantidade("ouro");
    EXPECT_FALSE(w.responderAoLider("mediar").empty());
    EXPECT_TRUE(w.diplomacia.conflito.id.empty()) << "a paz";
    EXPECT_EQ(ouro - w.inventario.quantidade("ouro"), dados().diplomacia.mediar.at("ouro") / 2);
}

TEST(Visitas, ABencaoESoParaAmigosUmaVezPorSemana) {
    for (const char* p : POVOS) {
        SCOPED_TRACE(p);
        World w = na(p, 0.0f);
        EXPECT_NE(w.podeReceberBencao(), "") << "ainda não são amigos";
        w.mudarRelacao(p, 20.0f);
        ASSERT_EQ(w.podeReceberBencao(), "");
        w.jogador.vida = 1;
        const LugarTerraDef& l = w.terraAtual()->lugar;
        std::map<std::string, int> antes;
        for (const auto& [r, q] : l.ganha) antes[r] = w.inventario.quantidade(r);
        w.receberBencao();
        if (l.cura) EXPECT_EQ(w.jogador.vida, w.jogador.vidaMax);
        EXPECT_GE(w.buffDano, l.dano);
        EXPECT_GE(w.buffDefesa, l.defesa);
        for (const auto& [r, q] : l.ganha) EXPECT_EQ(w.inventario.quantidade(r), antes[r] + q);
        EXPECT_NE(w.podeReceberBencao(), "");
        w.relogio.dia += dados().diplomacia.intervaloBencao;
        EXPECT_EQ(w.podeReceberBencao(), "");
    }
}

TEST(Visitas, OPovoAndaFalaESeRecolhe) {
    World w = na("tribos", 40.0f);
    ASSERT_EQ(static_cast<int>(w.reg.view<Vizinho>().size()), w.terraAtual()->gente);
    std::map<entt::entity, glm::vec2> antes;
    for (auto [e, p, v] : w.reg.view<const Posicao, const Vizinho>().each()) antes[e] = p.v;
    for (int k = 0; k < 60 * 20; ++k) w.passo(1.0f / 60.0f, {});
    int andaram = 0;
    for (const auto& [e, p] : antes) andaram += glm::distance(p, w.reg.get<Posicao>(e).v) > 8.0f;
    EXPECT_GE(andaram, 3);
    const auto e = antes.begin()->first;
    w.falarComVizinho(e);
    const auto& falas = w.terraAtual()->falas.at("amigo");
    const Vizinho& v = w.reg.get<Vizinho>(e);
    EXPECT_GT(v.falando, 0.0f);
    EXPECT_TRUE(std::ranges::any_of(falas, [&](const std::string& f) { return w.concorda(f) == v.fala; })) << v.fala;
    EXPECT_EQ(v.fala.find('{'), std::string::npos);
    w.relogio.minutos = 22 * 60;
    for (int k = 0; k < 60 * 12; ++k) w.passo(1.0f / 60.0f, {});
    for (auto [x, q] : w.reg.view<const Vizinho>().each()) EXPECT_TRUE(q.dormindo);
}

TEST(Visitas, TodaFalaConcorda) {
    for (const char* reina : {"Aren", "Petra"}) {
        const bool ela = std::string(reina) == "Petra";
        for (const char* p : POVOS)
            for (const float relacao : {-20.0f, 0.0f, 60.0f}) {
                SCOPED_TRACE(std::format("{} em {} ({})", reina, p, relacao));
                World w = na(p, relacao);
                w.linhagem.membro(w.linhagem.atual)->nome = reina;
                auto limpo = [&](const std::string& s) {
                    EXPECT_EQ(s.find_first_of("{|}"), std::string::npos) << s;
                    if (ela) EXPECT_EQ(s.find("herdeiro"), std::string::npos) << s;
                    else EXPECT_EQ(s.find("herdeira"), std::string::npos) << s;
                };
                for (int volta = 0; volta < 3; ++volta, ++w.relogio.dia) {  // na primeira volta ainda não se conhecem; em cada dia, outra história
                    const Audiencia a = w.audienciaDoLider(volta == 2);
                    limpo(a.texto);
                    for (const OpcaoAudiencia& o : a.opcoes) limpo(o.resposta);
                    w.responderAoLider("historia");
                }
                const auto e = w.reg.view<Vizinho>().front();
                for (int k = 0; k < 6; ++k) w.falarComVizinho(e), limpo(w.reg.get<Vizinho>(e).fala);
                limpo(w.concorda(w.terraAtual()->lugar.texto));
            }
    }
}

TEST(Visitas, NoValeDoLoboAChuvaENeve) {
    World w = na("tribos");
    bool molhou = false;
    for (int d = 0; d < 60; ++d, ++w.relogio.dia)
        if (w.tempoHoje().rega) {
            molhou = true;
            EXPECT_EQ(w.tempoAqui().id, "neve");
        }
    EXPECT_TRUE(molhou) << "em 60 dias chove";
}

TEST(SaveV23, GuardaAsVisitas) {
    const auto pasta = std::filesystem::temp_directory_path() / "koa_v23";
    std::filesystem::remove_all(pasta);
    World w = na("ordem", 30.0f);
    ASSERT_FALSE(w.responderAoLider("historia").empty());
    w.receberBencao();
    SaveSystem s(pasta);
    ASSERT_TRUE(s.salvar(w.capturar()));
    const auto d = s.carregar();
    ASSERT_TRUE(d);
    World w2 = comEstrada();
    w2.aplicar(*d);
    EXPECT_EQ(w2.regiaoAtual, "terra_ordem");
    ASSERT_NE(w2.terraAtual(), nullptr);
    EXPECT_EQ(static_cast<int>(w2.reg.view<Vizinho>().size()), w2.terraAtual()->gente);
    EXPECT_EQ(w2.diplomacia.conversaDia, w.diplomacia.conversaDia);
    EXPECT_EQ(w2.diplomacia.bencaoDia, w.diplomacia.bencaoDia);
    EXPECT_NE(w2.podeReceberBencao(), "");
    std::filesystem::remove_all(pasta);
}
