// 1.32: gestos por código, quedas dos derrotados e o tempo dentro da Torre
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <format>
#include <glm/geometric.hpp>

#include "Engine/Platform/FileSystem.h"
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

TEST(Animacao, CadaChefeTemOsQuadrosProprios) {
    const auto atlas = ke::fs::lerTexto(std::filesystem::path(PASTA_DATA).parent_path() / "Assets/Sprites/atlas.json");
    ASSERT_TRUE(atlas);
    int chefes = 0;
    for (const auto& [id, d] : dados().inimigos) {
        if (!d.chefe) continue;
        ++chefes;
        for (const char* pose : {"arma", "golpe", "abalo", "joelhos", "caido"}) {
            if (std::string(pose) == "joelhos" && dados().chamados.brasaDoInimigo(id)) continue;  // 1.36: a brasa não se rende
            EXPECT_NE(atlas->find(std::format("\"inimigo_{}_{}\"", d.aparencia.empty() ? id : d.aparencia, pose)), std::string::npos) << id << " " << pose;
        }
    }
    EXPECT_EQ(chefes, 8);  // 4 da história + 4 brasas
}

TEST(Animacao, OQuadroDoChefeSegueALuta) {
    const InimigoDef& varek = dados().inimigos.at("varek");
    Inimigo i;
    EXPECT_EQ(poseDesenhada(i, varek, true), "") << "andando, os quadros do passo";
    i.perseguindo = true;
    i.recarga = 0.1f;
    EXPECT_EQ(poseDesenhada(i, varek, true), "arma");
    EXPECT_EQ(poseDesenhada(i, varek, false), "") << "longe do herói, não ergue a arma à toa";
    i.atacar({1.0f, 0.0f});
    i.ataque *= 0.5f;
    EXPECT_EQ(poseDesenhada(i, varek, true), "golpe");
    i.preparo = 0.3f;
    EXPECT_EQ(poseDesenhada(i, varek, true), "arma") << "o aviso do golpe em área";
    i.empurrao = {100.0f, 0.0f};
    EXPECT_EQ(poseDesenhada(i, varek, true), "abalo");
    i.rendido = true;
    EXPECT_EQ(poseDesenhada(i, varek, true), "joelhos");
}

// 1.35: as criaturas comuns também têm quadros desenhados
TEST(Animacao, CadaCriaturaTemOsQuadrosProprios) {
    const auto atlas = ke::fs::lerTexto(std::filesystem::path(PASTA_DATA).parent_path() / "Assets/Sprites/atlas.json");
    ASSERT_TRUE(atlas);
    int comuns = 0;
    for (const auto& [id, d] : dados().inimigos) {
        if (d.chefe) continue;
        ++comuns;
        for (const char* pose : {"passo", "arma", "golpe", "abalo", "caido"}) {
            const std::string nome = std::format("inimigo_{}_{}", d.aparencia.empty() ? id : d.aparencia, pose);
            EXPECT_NE(atlas->find("\"" + nome + "\""), std::string::npos) << nome;
            EXPECT_TRUE(std::filesystem::exists(std::filesystem::path(PASTA_DATA).parent_path() / "Assets/Arte" / (nome + ".png"))) << nome;
        }
    }
    EXPECT_EQ(comuns, 10);
}

TEST(Animacao, OQuadroDaCriaturaSegueALuta) {
    const InimigoDef& lobo = dados().inimigos.at("lobo");
    Inimigo i;
    EXPECT_EQ(poseDesenhada(i, lobo, true), "");
    i.empurrao = {100.0f, 0.0f};
    EXPECT_EQ(poseDesenhada(i, lobo, true), "") << "o tranco é dos chefes; nos outros vale a dor";
    i.atacar({1.0f, 0.0f});
    EXPECT_EQ(poseDesenhada(i, lobo, false), "arma") << "o ataque a um soldado aparece mesmo com o herói longe";
    i.ataque *= 0.5f;
    EXPECT_EQ(poseDesenhada(i, lobo, false), "golpe");
    EXPECT_GT(poseDoQuadro(i, lobo, "golpe", 0.0f, 0.0f).desloc.x, 0.0f) << "o bote vai na direção do alvo";
    i.dor = 0.1f;
    EXPECT_EQ(poseDesenhada(i, lobo, true), "abalo");
    // Quem flutua não troca de quadro a cada passo: desliza
    const InimigoDef& sombra = dados().inimigos.at("sombra");
    Inimigo s;
    EXPECT_EQ(quadroInimigo(s, sombra), 0);
    s.andando = true;
    for (float t : {0.0f, 0.1f, 0.2f, 0.3f}) {
        s.tempoAnim = t;
        EXPECT_EQ(quadroInimigo(s, sombra), 1);
    }
}

TEST(Animacao, OGolemDespedacadoFicaNoChao) {
    for (const char* opcao : {"derrotar", "pacto"}) {
        World w = floresta();
        w.entrarRegiao("minas", {10, 10}, Direcao::Baixo);
        const entt::entity g = primeiro(w, "golem_cinzas");
        ASSERT_TRUE(w.reg.valid(g));
        ASSERT_TRUE(w.escolher("golem_cinzas", opcao));
        EXPECT_EQ(w.reg.view<Caindo>().size(), std::string(opcao) == "derrotar" ? 1u : 0u) << opcao;
        passos(w, 160);
        EXPECT_TRUE(w.reg.view<Caindo>().empty());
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
