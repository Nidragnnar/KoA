// 1.32: gestos por código, quedas dos derrotados e o tempo dentro da Torre
#include <gtest/gtest.h>

#include <cmath>
#include <glm/geometric.hpp>

#include "Game/Exploration/Components.h"
#include "Game/Render/Animacao.h"
#include "Game/World/World.h"

using namespace koa;

namespace {

const GameData& dados() {
    static const GameData d = [] {
        GameData g;
        std::string erro;
        EXPECT_TRUE(g.carregar(PASTA_DATA, &erro)) << erro;
        return g;
    }();
    return d;
}

World floresta() {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    w.entrarRegiao("floresta", {10, 10}, Direcao::Baixo);
    return w;
}

void passos(World& w, int n, EntradaMundo e = {}) {
    for (int i = 0; i < n; ++i) w.passo(1.0f / 60.0f, e);
}

entt::entity primeiro(World& w, const std::string& tipo) {
    for (auto [e, i] : w.reg.view<Inimigo>().each())
        if (i.tipo == tipo) return e;
    return entt::null;
}

}

TEST(Animacao, OsPesNaoSaemDoLugar) {
    const glm::vec2 pe{100, 80}, tam{16, 24};
    const auto normal = cantosDaPose({}, pe, tam);
    EXPECT_EQ(normal[0], glm::vec2(92, 56));
    EXPECT_EQ(normal[2], glm::vec2(108, 80));
    Pose p;
    p.estica = {1.0f, 0.8f};
    p.inclina = 6.0f;
    const auto q = cantosDaPose(p, pe, tam);
    EXPECT_EQ(q[3], glm::vec2(92, 80)) << "encolher e inclinar não move a base";
    EXPECT_EQ(q[2], glm::vec2(108, 80));
    EXPECT_GT(q[0].y, normal[0].y);
    EXPECT_FLOAT_EQ(q[0].x, 98.0f);
}

TEST(Animacao, TodosOsPersonagensSeMexemParados) {
    // Em 3 segundos, a pose de quem está parado precisa mudar (ninguém congela)
    for (const auto& [id, d] : dados().inimigos) {
        Inimigo i;
        i.tipo = id;
        float menor = 1e9f, maior = -1e9f;
        for (int t = 0; t < 180; ++t) {
            const auto c = cantosDaPose(poseInimigo(i, d, t / 60.0f, 0.0f), {0, 0}, glm::vec2(d.tamanho));
            menor = std::min(menor, c[0].y), maior = std::max(maior, c[0].y);
        }
        EXPECT_GE(maior - menor, 0.5f) << id << " fica imóvel";
        EXPECT_LE(maior - menor, 8.0f) << id << " se mexe demais";
    }
}

TEST(Animacao, AsAcoesDaRotinaTemGesto) {
    // As ações citadas na tabela de gestos precisam existir nas rotinas (e o ferreiro bate mais que quem só respira)
    std::set<std::string> acoes;
    for (const auto& [id, n] : dados().npcs)
        for (const auto& r : n.rotina) acoes.insert(r.acao);
    for (const char* a : {"trabalhar", "lavrar", "capinar a horta velha", "cuidar dos túmulos", "colher cogumelos", "cozinhar", "buscar água", "conversar", "contar histórias", "vender", "servir sopa"}) {
        EXPECT_TRUE(acoes.contains(a)) << a;
        float dif = 0.0f;
        for (int t = 0; t < 240; ++t) {
            const Pose p = poseAcao(a, Direcao::Direita, t / 60.0f, 0.0f), q = poseParado(t / 60.0f, 0.0f);
            dif = std::max({dif, std::abs(p.inclina - q.inclina), std::abs(p.desloc.y - q.desloc.y), std::abs(p.estica.y - q.estica.y) * 24.0f});
        }
        EXPECT_GT(dif, 1.0f) << a;
    }
}

TEST(Animacao, OInimigoDaOBoteQuandoFere) {
    World w = floresta();
    const entt::entity lobo = primeiro(w, "lobo");
    ASSERT_TRUE(w.reg.valid(lobo));
    w.jogador.vida = w.jogador.vidaMax;
    w.jogador.invulneravel = 0.0f;
    w.jogador.pos = w.reg.get<Posicao>(lobo).v + glm::vec2(8, 0);
    bool bote = false;
    for (int k = 0; k < 60 && !bote; ++k) {
        passos(w, 1);
        bote = w.reg.get<Inimigo>(lobo).ataque > 0.0f;
    }
    ASSERT_TRUE(bote);
    EXPECT_LT(w.jogador.vida, w.jogador.vidaMax) << "o gesto acompanha o ferimento";
    EXPECT_GT(w.reg.get<Inimigo>(lobo).mira.x, 0.0f) << "o bote vai na direção do herói";
    w.jogador.pos += glm::vec2(400, 0);
    passos(w, 30);
    EXPECT_EQ(w.reg.get<Inimigo>(lobo).ataque, 0.0f) << "o gesto acaba sozinho";
}

TEST(Animacao, ODerrotadoCaiESome) {
    World w = floresta();
    const entt::entity e = primeiro(w, "sombra");
    ASSERT_TRUE(w.reg.valid(e));
    w.reg.get<Inimigo>(e).vida = 1;
    const int antes = w.abates["sombra"];
    w.jogador.pos = w.reg.get<Posicao>(e).v + glm::vec2(0, 12);
    w.jogador.dir = Direcao::Cima;
    w.jogador.invulneravel = 99.0f;
    w.passo(1.0f / 60.0f, {{0, 0}, false, false, true});
    passos(w, 18);
    ASSERT_FALSE(w.reg.valid(e));
    EXPECT_EQ(w.abates["sombra"], antes + 1) << "conta na hora, sem esperar a queda";
    ASSERT_EQ(w.reg.view<Caindo>().size(), 1u);
    passos(w, 60);
    EXPECT_TRUE(w.reg.view<Caindo>().empty());
}

TEST(Animacao, AQuedaTerminaInvisivel) {
    for (const char* a : {"", "quatro", "pesado", "flutua"}) {
        EXPECT_FLOAT_EQ(poseQueda(a, 0.0f, 1.0f, {32, 48}).alfa, 1.0f) << a;
        EXPECT_FLOAT_EQ(poseQueda(a, 1.0f, 1.0f, {32, 48}).alfa, 0.0f) << a;
    }
}

TEST(Clima, NaoChoveDentroDaTorre) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (int dia = 1; dia <= 200; ++dia) {
        w.relogio.dia = dia;
        if (w.tempoHoje().id == "chuva") break;
    }
    ASSERT_EQ(w.tempoAqui().id, "chuva");
    w.entrarRegiao("torre", {14, 18}, Direcao::Cima);
    EXPECT_EQ(w.tempoAqui().id, "limpo") << "a Torre é coberta";
    w.entrarRegiao("pantano", {10, 10}, Direcao::Baixo);
    EXPECT_EQ(w.tempoAqui().id, "chuva") << "no pântano, a céu aberto, chove";
}
