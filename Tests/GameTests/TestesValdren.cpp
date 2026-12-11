// Reconstrução visual de Valdren (1.21): o mapa redesenhado continua andável. Todo lugar das rotinas, a horta, os fragmentos,
// a entrada das hordas, o posto dos soldados e a saída leste se alcançam a pé a partir da praça, com o mesmo bloqueio que os
// moradores usam (tiles sólidos e colisores)
#include <gtest/gtest.h>

#include <filesystem>
#include <format>
#include <set>

#include "Engine/Physics/Collision.h"
#include "Engine/World/Pathfinding.h"
#include "Game/Combat/Combate.h"
#include "Game/Exploration/Components.h"
#include "Game/World/World.h"
#include "Game/Save/SaveSystem.h"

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

// O mesmo bloqueio de World::tileBloqueado: tile sólido ou colisor (com 2 px de folga nas quinas)
std::vector<char> bloqueios(const World& w) {
    const int L = w.mapa.largura(), A = w.mapa.altura();
    std::vector<char> b(static_cast<size_t>(L * A), 0);
    for (int y = 0; y < A; ++y)
        for (int x = 0; x < L; ++x) b[y * L + x] = w.mapa.em(x, y).solido;
    for (const ke::AABB& c : w.obstaculos()) {
        const int x0 = static_cast<int>(c.min.x + 2) / 16, x1 = static_cast<int>(c.max.x - 2) / 16;
        const int y0 = static_cast<int>(c.min.y + 2) / 16, y1 = static_cast<int>(c.max.y - 2) / 16;
        for (int ty = y0; ty <= y1; ++ty)
            for (int tx = x0; tx <= x1; ++tx)
                if (w.mapa.dentro(tx, ty)) b[ty * L + tx] = 1;
    }
    return b;
}

}

// Confere que tudo se alcança a pé a partir da praça no estado atual do mundo (obras e era incluídas)
void conferirAlcance(const World& w, const std::string& contexto) {
    SCOPED_TRACE(contexto);
    const auto b = bloqueios(w);
    const int L = w.mapa.largura();
    auto bloqueado = [&](int x, int y) { return !w.mapa.dentro(x, y) || b[y * L + x]; };
    const glm::ivec2 praca = w.locais.at("praca");
    ASSERT_FALSE(bloqueado(praca.x, praca.y));

    std::vector<std::pair<std::string, glm::ivec2>> alvos;
    for (const auto& [nome, t] : w.locais) alvos.push_back({"local " + nome, t});
    for (const glm::ivec2 t : dados().cotidiano.canteiros) alvos.push_back({"canteiro", t + glm::ivec2(0, 1)});  // a horta se usa de baixo
    for (const PistaDef& p : dados().lore.pistas)
        if (p.regiao == "vilarejo") alvos.push_back({"fragmento " + p.id, p.tile});
    for (const glm::ivec2 t : dados().defesa.entrada) alvos.push_back({"entrada das hordas", t});
    for (const glm::ivec2 t : dados().defesa.postoSoldados) alvos.push_back({"posto dos soldados", t});
    for (const Saida& s : w.infoAtual().saidas) alvos.push_back({"saída para " + s.destino, s.tile});
    alvos.push_back({"chegada do herdeiro", glm::ivec2(w.spawn) / 16});
    alvos.push_back({"ponta do píer", {32, 36}});  // 1.22: as tábuas sobre o lago se andam

    for (const auto& [nome, t] : alvos) {
        EXPECT_FALSE(bloqueado(t.x, t.y)) << nome << " em (" << t.x << ", " << t.y << ") está bloqueado";
        if (bloqueado(t.x, t.y)) continue;
        EXPECT_FALSE(ke::buscarCaminho(w.mapa.largura(), w.mapa.altura(), praca, t, bloqueado).empty() && praca != t)
            << "sem caminho da praça até " << nome << " em (" << t.x << ", " << t.y << ")";
    }
}

TEST(Valdren, TudoSeAlcancaAPeAPartirDaPraca) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    EXPECT_EQ(w.mapa.em(32, 36).terreno, T_AGUA) << "o píer fica sobre a água";
    // 1.27 (etapa 8): em todas as eras (a fonte, os enfeites e as trocas por era não fecham caminho)
    for (int era = 0; era <= 3; ++era) {
        w.reino.eraVisual = static_cast<float>(era);
        conferirAlcance(w, std::format("era {}", era));
    }
}

// 1.27 (etapa 8): os saves reais de cada versão (v1 a v17) abertos no mapa novo: as obras de quem já jogou não fecham caminho,
// e o herdeiro não acorda preso dentro de uma árvore nova
TEST(Valdren, SavesAntigosNoMapaNovo) {
    namespace fs = std::filesystem;
    int abertos = 0;
    for (const auto& versao : fs::directory_iterator(fs::path(PASTA_FIXTURES) / "saves")) {
        const auto pasta = fs::temp_directory_path() / ("koa_valdren_" + versao.path().filename().string());
        fs::remove_all(pasta);
        fs::copy(versao.path(), pasta, fs::copy_options::recursive);
        SaveSystem s(pasta);
        std::string erro;
        const auto d = s.carregar("Save_001", &erro);
        ASSERT_TRUE(d) << erro;
        World w;
        ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
        w.aplicar(*d);
        if (w.noVilarejo()) {
            conferirAlcance(w, "save " + versao.path().filename().string());
            EXPECT_FALSE(ke::colide(w.mapa, w.jogador.caixa(), w.obstaculos())) << "herdeiro preso no save " << versao.path().filename().string();
        }
        fs::remove_all(pasta);
        ++abertos;
    }
    EXPECT_EQ(abertos, 16);
}
// Save de quem construiu num lugar onde o mapa novo pôs uma árvore (ou um enfeite): ao carregar, a obra fica e o objeto sai
TEST(Valdren, ObraAntigaTiraOQueOMapaNovoPosEmbaixo) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 999);
    glm::ivec2 lugar{-1};
    for (int y = 22; y < 32 && lugar.x < 0; ++y)
        for (int x = 36; x < 56 && lugar.x < 0; ++x)
            if (w.podeConstruir("moradia", {x, y})) lugar = {x, y};
    ASSERT_NE(lugar.x, -1) << "nenhum lugar livre para a moradia";
    ASSERT_FALSE(w.construir("moradia", lugar).empty());
    const DadosSave d = w.capturar();

    World novo;
    ASSERT_TRUE(novo.carregar(dados(), PASTA_DATA, &erro)) << erro;
    const auto arvore = novo.reg.create();  // o "mapa novo": uma árvore bem no meio da obra
    novo.reg.emplace<Posicao>(arvore, glm::vec2(lugar * 16) + glm::vec2(24.0f, 14.0f));
    novo.reg.emplace<IdMundo>(arvore, "arvore_do_mapa_novo");
    novo.reg.emplace<Visual>(arvore, "arvore_morta_0");
    novo.reg.emplace<Colisor>(arvore, glm::vec2{4, 3}, glm::vec2{0, -2});
    novo.aplicar(d);
    EXPECT_FALSE(novo.reg.valid(arvore)) << "a árvore embaixo da obra tem que sair";
    EXPECT_EQ(novo.reino.construcoes.size(), w.reino.construcoes.size());
}

// 1.23: o vilarejo sorteia árvores variadas (pinheiros, outono) e a floresta segue com as de sempre; a cena miúda não cobre
// os lugares dos moradores, e o que ficar embaixo de uma obra some
TEST(Valdren, ArvoresVariadasECenaQueNaoAtrapalha) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    std::set<std::string> tipos;
    for (auto [e, c, v] : w.reg.view<const Coletavel, const Visual>().each())
        if (c.tipo == "arvore") tipos.insert(v.sprite);
    EXPECT_GE(tipos.size(), 5u) << "pinheiros, árvore de outono e as de sempre";
    int miudezas = 0;
    for (auto [e, p, en] : w.reg.view<const Posicao, const Enfeite>().each()) {
        const glm::ivec2 t{static_cast<int>(p.v.x) / 16, static_cast<int>(p.v.y) / 16};
        for (const auto& [nome, l] : w.locais) EXPECT_NE(t, l) << "um enfeite cobre o lugar " << nome;
        ++miudezas;
    }
    EXPECT_GT(miudezas, 60);
    w.entrarRegiao("floresta", {10, 10}, Direcao::Baixo);
    for (auto [e, c, v] : w.reg.view<const Coletavel, const Visual>().each())
        if (c.tipo == "arvore") EXPECT_TRUE(v.sprite.starts_with("arvore_morta_")) << v.sprite << " na floresta";
    w.entrarRegiao("vilarejo", {60, 18}, Direcao::Esquerda);
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 999);
    glm::ivec2 lugar{-1};
    for (int y = 22; y < 32 && lugar.x < 0; ++y)
        for (int x = 36; x < 56 && lugar.x < 0; ++x)
            if (w.podeConstruir("moradia", {x, y})) lugar = {x, y};
    ASSERT_NE(lugar.x, -1);
    const glm::vec2 dentro = glm::vec2(lugar * 16) + glm::vec2(20.0f, 14.0f);
    EXPECT_FALSE(w.cobertoPorObra(dentro));
    ASSERT_FALSE(w.construir("moradia", lugar).empty());
    EXPECT_TRUE(w.cobertoPorObra(dentro)) << "o capim embaixo da moradia some";
}

// 1.24: a janela da casa acende quando o dono está em casa acordado: o Bram volta às 21:00, dorme às 22:00 e passa o dia na forja
TEST(Valdren, CasaAcendeComODonoEmCasaAcordado) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    int casas = 0;
    for (auto [e, jc] : w.reg.view<const JanelasDeCasa>().each()) {
        ++casas;
        EXPECT_FALSE(jc.janelas.empty()) << jc.dono;
        EXPECT_TRUE(w.morador(jc.dono) != entt::null) << jc.dono;
    }
    EXPECT_EQ(casas, 5);
    auto acesaAs = [&](int hora, int minuto) {
        w.relogio.minutos = hora * 60.0f + minuto;
        w.posicionarMoradores();
        return w.casaAcesa("bram");
    };
    EXPECT_TRUE(acesaAs(21, 30)) << "voltou para casa";
    EXPECT_FALSE(acesaAs(23, 0)) << "dormindo";
    EXPECT_FALSE(acesaAs(10, 0)) << "na forja";
    EXPECT_TRUE(acesaAs(6, 30)) << "acordou em casa";
}

// 1.25: galinhas soltas ciscando desde o começo (não comem nem produzem) e sentinelas de dia só com soldados nos postos
TEST(Valdren, BichosSoltosESentinelas) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    int soltos = 0;
    for (auto [e, a] : w.reg.view<const Animal>().each()) soltos += a.chave.starts_with("solto#");
    EXPECT_EQ(soltos, 5);
    // Uma noite: os soltos não comem nem botam ovo
    w.inventario.definir("comida", 50);
    w.dormir(false);
    EXPECT_EQ(w.inventario.quantidade("ovo"), 0) << "galinha solta não é do reino";
    // Sem soldados nos postos, nenhuma sentinela
    w.relogio.minutos = 10 * 60.0f;
    EXPECT_EQ(w.sentinelasDesejadas(), 0);
    // Com um posto de guarda: de dia elas andam, de noite somem
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 2000);
    glm::ivec2 lugar{-1};
    for (int y = 22; y < 32 && lugar.x < 0; ++y)
        for (int x = 36; x < 56 && lugar.x < 0; ++x)
            if (w.podeConstruir("posto_guarda", {x, y})) lugar = {x, y};
    ASSERT_NE(lugar.x, -1);
    const std::string id = w.construir("posto_guarda", lugar);
    ASSERT_FALSE(id.empty());
    w.dormir(false);  // a obra fica pronta de manhã
    w.relogio.minutos = 10 * 60.0f;
    EXPECT_GE(w.sentinelasDesejadas(), 1);
    for (int i = 0; i < 120; ++i) w.passo(1.0f / 60.0f, {});
    int sentinelas = 0;
    for (auto e : w.reg.view<Sentinela>()) sentinelas += e != entt::null;
    EXPECT_EQ(sentinelas, w.sentinelasDesejadas());
    w.relogio.minutos = 21 * 60.0f;
    EXPECT_EQ(w.sentinelasDesejadas(), 0) << "de noite a ronda acaba";
}

// 1.26: o vilarejo muda com as eras: o abandono (entulho, carroça quebrada, poças, troncos, a horta velha) some, e chegam
// os canteiros de flores e a horta cuidada (Reino Renascido) e os postes de cristal (Alta Fantasia)
TEST(Valdren, EstagiosDasEras) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    auto aparece = [&](const std::string& sprite) {  // quantos desse enfeite aparecem agora
        int n = 0;
        for (auto [e, p, v, en] : w.reg.view<const Posicao, const Visual, const Enfeite>().each())
            n += v.sprite == sprite && w.enfeiteNaEra(en, p.v);
        return n;
    };
    const char* abandono[] = {"entulho", "carroca_quebrada"};
    const char* tardios[] = {"tronco_caido", "poca", "horta_velha"};
    for (const char* s : abandono) EXPECT_GT(aparece(s), 0) << s << " na era das cinzas";
    for (const char* s : tardios) EXPECT_GT(aparece(s), 0) << s << " na era das cinzas";
    EXPECT_EQ(aparece("canteiro_flores_0") + aparece("poste_cristal") + aparece("horta_cuidada"), 0);
    w.reino.eraVisual = 1.0f;  // o Despertar
    for (const char* s : abandono) EXPECT_EQ(aparece(s), 0) << s << " some no Despertar";
    for (const char* s : tardios) EXPECT_GT(aparece(s), 0) << s << " ainda no Despertar";
    w.reino.eraVisual = 2.0f;  // o Reino Renascido
    for (const char* s : tardios) EXPECT_EQ(aparece(s), 0) << s << " some no Reino Renascido";
    EXPECT_GT(aparece("canteiro_flores_0"), 0);
    EXPECT_EQ(aparece("horta_cuidada"), 1);
    EXPECT_EQ(aparece("poste_cristal"), 0);
    w.reino.eraVisual = 3.0f;  // a Alta Fantasia
    EXPECT_EQ(aparece("poste_cristal"), 3);
}