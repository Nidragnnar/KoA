// 1.36: o chamado do reinado: a escolha, a brasa do eco, a grande obra, a união dos povos, a sucessão e o save v19
#include <gtest/gtest.h>

#include <filesystem>

#include <glm/geometric.hpp>

#include "Engine/Platform/FileSystem.h"
#include "Engine/World/Pathfinding.h"
#include "Game/Exploration/Components.h"
#include "Game/Save/SaveSystem.h"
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

World naCoroa(const std::string& final = "aprisionar", std::vector<std::string> tracos = {}) {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (int e = 1; e <= 3; ++e) w.marcar("era:" + std::to_string(e), "", true);
    w.reino.eraConquistada = 3;
    w.marcar("final:" + final, "", true);
    w.marcar("era:coroa_eterna", "Coroa", true);
    for (const char* r : {"ouro", "madeira", "pedra", "comida", "cristal"}) w.inventario.definir(r, 9000);
    for (Membro& m : w.linhagem.membros)
        if (m.id == w.linhagem.atual) m.tracos = std::move(tracos);
    return w;
}

bool oferece(const World& w, const std::string& id) {
    return std::ranges::any_of(w.chamadosOferecidos(), [&](const OpcaoChamado& o) { return o.id == id; });
}

glm::ivec2 lugarLivre(const World& w, const std::string& def) {
    for (int raio = 0; raio < 34; ++raio)
        for (int dy = -raio; dy <= raio; ++dy)
            for (int dx = -raio; dx <= raio; ++dx)
                if (std::max(std::abs(dx), std::abs(dy)) == raio && w.podeConstruir(def, glm::ivec2(30 + dx, 26 + dy))) return {30 + dx, 26 + dy};
    return {-1, -1};
}

entt::entity achar(const World& w, const std::string& tipo) {
    for (auto [e, i] : w.reg.view<const Inimigo>().each())
        if (i.tipo == tipo) return e;
    return entt::null;
}

// Vai até a brasa e dá o último golpe
bool vencerBrasa(World& w) {
    const BrasaDef& b = *dados().chamados.brasa(w.chamado.alvo);
    w.entrarRegiao(b.regiao, b.tile + glm::ivec2(0, 1), Direcao::Cima);
    const entt::entity e = achar(w, b.inimigo);
    if (e == entt::null) return false;
    w.reg.get<Inimigo>(e).vida = 1;
    w.jogador.pos = w.reg.get<Posicao>(e).v + glm::vec2(0, 14);
    w.jogador.dir = Direcao::Cima;
    w.golpearComEspada();
    return achar(w, b.inimigo) == entt::null;
}

}

TEST(Chamado, SoDepoisDaCoroaEDoisPorVez) {
    World w;
    std::string erro;
    ASSERT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    EXPECT_TRUE(w.chamadosOferecidos().empty()) << "antes da Coroa Eterna não há chamado";
    EXPECT_FALSE(w.aceitarChamado("cacar"));
    EXPECT_EQ(dados().chamados.chamados.size(), 3u);
    World c = naCoroa();
    ASSERT_EQ(c.chamadosOferecidos().size(), 2u);
    EXPECT_FALSE(c.aceitarChamado("nenhum"));
    // Quem reina e o final escolhido puxam as opções
    EXPECT_EQ(naCoroa("aprisionar", {"valente"}).chamadosOferecidos()[0].id, "cacar");
    EXPECT_EQ(naCoroa("aprisionar", {"sabio"}).chamadosOferecidos()[0].id, "obra");
    EXPECT_EQ(naCoroa("aprisionar", {"carismatico"}).chamadosOferecidos()[0].id, "unir");
    EXPECT_EQ(naCoroa("destruir").chamadosOferecidos()[0].id, "unir");
    EXPECT_EQ(naCoroa("unir").chamadosOferecidos()[0].id, "cacar");
    ASSERT_TRUE(c.aceitarChamado(c.chamadosOferecidos()[0].id));
    EXPECT_TRUE(c.chamadosOferecidos().empty()) << "um chamado por reinado";
    EXPECT_FALSE(c.objetivoDoChamado().empty());
}

TEST(Chamado, TodaBrasaTemLugarESeAlcanca) {
    for (const BrasaDef& b : dados().chamados.brasas) {
        SCOPED_TRACE(b.regiao);
        World w = naCoroa("unir", {"valente"});
        const InimigoDef& d = dados().inimigos.at(b.inimigo);
        EXPECT_TRUE(d.chefe);
        w.estadoRegioes[b.regiao].corrupcao = 99.0f;  // a mais escura é a escolhida
        ASSERT_EQ(w.chamadosOferecidos()[0], (OpcaoChamado{"cacar", b.regiao}));
        ASSERT_TRUE(w.aceitarChamado("cacar"));
        // Chega pela saída da região e vai até ela
        w.entrarRegiao(b.regiao, b.tile, Direcao::Cima);
        ASSERT_FALSE(w.infoAtual().saidas.empty());
        const glm::ivec2 porta = w.infoAtual().saidas.front().tile;
        auto bloqueado = [&](int x, int y) { return !w.mapa.dentro(x, y) || w.mapa.em(x, y).solido; };
        EXPECT_FALSE(bloqueado(b.tile.x, b.tile.y)) << "a brasa nasce dentro de uma parede";
        EXPECT_FALSE(ke::buscarCaminho(w.mapa.largura(), w.mapa.altura(), porta, b.tile, bloqueado).empty()) << "sem caminho da entrada até a brasa";
        const entt::entity e = achar(w, b.inimigo);
        ASSERT_TRUE(e != entt::null);
        EXPECT_FALSE(ke::colide(w.mapa, {w.reg.get<Posicao>(e).v - glm::vec2(8, 6), w.reg.get<Posicao>(e).v + glm::vec2(8, 0)}, {}));
        EXPECT_EQ(w.reg.get<Inimigo>(e).vidaMax, static_cast<int>(std::round(d.vida * 0.8f))) << "vocação: 20% menos vida";
        EXPECT_TRUE(w.reg.all_of<Luz>(e));
        w.dormir(false);
        w.entrarRegiao(b.regiao, b.tile, Direcao::Cima);
        int quantas = 0;
        for (auto [x, i] : w.reg.view<const Inimigo>().each()) quantas += i.tipo == b.inimigo;
        EXPECT_EQ(quantas, 1) << "uma só, mesmo depois da noite";
    }
}

TEST(Chamado, TresBrasasCalamOEco) {
    World w = naCoroa("unir", {"valente"});
    const float cheio = dados().coroa.ecoForca;
    EXPECT_FLOAT_EQ(w.forcaDoEco(), cheio);
    std::set<std::string> regioes;
    for (int k = 1; k <= 3; ++k) {
        ASSERT_TRUE(w.aceitarChamado("cacar")) << k;
        const std::string regiao = w.chamado.alvo;
        EXPECT_TRUE(regioes.insert(regiao).second) << "uma região por caçada";
        const int ouro = w.inventario.quantidade("ouro");
        ASSERT_TRUE(vencerBrasa(w));
        EXPECT_TRUE(w.chamado.cumprido);
        EXPECT_GE(w.inventario.quantidade("ouro"), ouro + dados().chamados.ouroCaca);
        EXPECT_LE(w.estadoRegioes.at(regiao).corrupcao, 5.0f);
        EXPECT_NEAR(w.forcaDoEco(), cheio * (3 - k) / 3.0f, 1e-4f);
        w.chamado.id.clear(), w.chamado.alvo.clear(), w.chamado.cumprido = false;  // o próximo reinado
    }
    EXPECT_FALSE(oferece(w, "cacar")) << "o eco se calou";
}

TEST(Chamado, AGrandeObraSobeEmTresEtapas) {
    World w = naCoroa("aprisionar", {"sabio"});
    EXPECT_FALSE(w.monumentoLiberado(dados().construcoes.at("farol"))) << "só com o chamado";
    ASSERT_TRUE(w.aceitarChamado("obra"));
    ASSERT_EQ(w.chamado.alvo, "farol");
    const glm::ivec2 t = lugarLivre(w, "farol");
    ASSERT_NE(t, glm::ivec2(-1, -1));
    ASSERT_FALSE(w.construir("farol", t).empty());
    const std::string id = w.obraDoTipo("farol")->id;
    w.dormir(false);
    EXPECT_FALSE(w.melhorarConstrucao(id)) << "os mestres pedem tempo";
    for (int nivel = 2; nivel <= 3; ++nivel) {
        for (int k = 0; k < dados().chamados.esperaVocacao; ++k) w.dormir(false);
        ASSERT_TRUE(w.melhorarConstrucao(id)) << w.requisitoProximoNivel(*w.obraDoTipo("farol"));
        EXPECT_EQ(w.obraDoTipo("farol")->level, nivel);
        EXPECT_EQ(w.chamado.cumprido, nivel == 3);
    }
    EXPECT_TRUE(w.marcos.contains("chamado:1"));
    EXPECT_EQ(w.titulo().id, "chamado");
}

TEST(Chamado, AObraPelaMetadeFicaParaOProximoReinado) {
    World w = naCoroa("aprisionar", {"sabio"});
    ASSERT_TRUE(w.aceitarChamado("obra"));
    ASSERT_FALSE(w.construir("farol", lugarLivre(w, "farol")).empty());
    w.dormir(false);
    w.chamado.id.clear(), w.chamado.alvo.clear();
    for (int k = 0; k < 6; ++k) w.dormir(false);
    EXPECT_FALSE(w.melhorarConstrucao(w.obraDoTipo("farol")->id)) << "sem o chamado, a obra fica parada";
    EXPECT_EQ(w.chamadosOferecidos()[0], (OpcaoChamado{"obra", "farol"}));
    ASSERT_TRUE(w.aceitarChamado("obra"));
    EXPECT_TRUE(w.melhorarConstrucao(w.obraDoTipo("farol")->id));
}

TEST(Chamado, UnirOsPovosPorEmissariosETratados) {
    for (const bool vocacao : {true, false}) {
        SCOPED_TRACE(vocacao ? "com vocação" : "sem vocação");
        World w = naCoroa("destruir", vocacao ? std::vector<std::string>{"carismatico"} : std::vector<std::string>{});
        ASSERT_TRUE(w.aceitarChamado("unir"));
        EXPECT_EQ(w.podeMandarEmissario("anoes"), "");
        const float antes = w.relacaoCom("anoes");
        ASSERT_TRUE(w.mandarEmissario("anoes"));
        EXPECT_NEAR(w.relacaoCom("anoes"), antes + (vocacao ? dados().chamados.ganhoVocacao : dados().chamados.ganho), 0.01f);
        EXPECT_FALSE(w.mandarEmissario("ordem")) << "um emissário por vez";
        // Sem mexer em nada por fora: só emissários e tratados levam até o fim num reinado (35 dias até envelhecer)
        int dias = 0;
        for (; dias < 34 && !w.chamado.cumprido; ++dias) {
            w.inventario.definir("comida", 300);  // um reino na Coroa tem hortas; este mundo de teste, não
            for (const char* t : {"rota_pedra", "pacto_saber", "tributo_cinzas"})
                if (w.podeAssinar(t).empty()) w.assinarTratado(t);
            for (const FaccaoDef& f : dados().faccoes.faccoes)
                if (w.relacaoCom(f.id) < dados().chamados.relacao && w.podeMandarEmissario(f.id).empty()) w.mandarEmissario(f.id);
            w.dormir(false);
        }
        EXPECT_TRUE(w.chamado.cumprido) << "unidos: " << w.povosUnidos() << " em " << dias << " dias";
        std::printf("união dos povos em %d dias (%s vocação)\n", dias, vocacao ? "com" : "sem");
        EXPECT_GT(dias, 8) << "não pode ser de graça";
    }
}

TEST(Chamado, APazRendeParaSempre) {
    World a = naCoroa(), b = naCoroa();
    b.chamado.feitos.push_back({"unir", "", 1});
    a.dormir(false);
    b.dormir(false);
    EXPECT_EQ(b.resumo().seguranca, a.resumo().seguranca + dados().chamados.seguranca);
}

TEST(Chamado, ASucessaoTrazOutroChamado) {
    World w = naCoroa("unir", {"valente"});
    ASSERT_TRUE(w.aceitarChamado("cacar"));
    const std::string regiao = w.chamado.alvo;
    Membro f;
    f.id = w.linhagem.proximoId++;
    f.nome = "Petra";
    f.genitor = w.linhagem.atual;
    f.adulto = f.vivo = true;
    f.nasceu = -100;
    w.linhagem.membros.push_back(f);
    w.linhagem.inicioReinado = -100;
    ASSERT_TRUE(w.passarCoroa(f.id)) << w.podeSuceder(f.id);
    EXPECT_TRUE(w.chamado.id.empty()) << "o que não foi cumprido se perde";
    EXPECT_TRUE(w.chamado.feitos.empty());
    EXPECT_FALSE(w.brasaAcesa(regiao));
    EXPECT_EQ(w.chamadosOferecidos().size(), 2u);
    w.entrarRegiao(regiao, dados().chamados.brasa(regiao)->tile, Direcao::Cima);
    EXPECT_TRUE(achar(w, dados().chamados.brasa(regiao)->inimigo) == entt::null) << "a brasa do reinado anterior se apagou";
}

TEST(SaveV19, GuardaOChamadoEMigraOsAntigos) {
    const auto pasta = std::filesystem::temp_directory_path() / "koa_teste_save_v19";
    std::filesystem::remove_all(pasta);
    World w = naCoroa("unir", {"valente"});
    w.chamado.feitos.push_back({"obra", "farol", 1});
    ASSERT_TRUE(w.aceitarChamado("cacar"));
    w.chamado.proximo = 77;
    SaveSystem s(pasta);
    ASSERT_TRUE(s.salvar(w.capturar()));
    EXPECT_TRUE(std::filesystem::exists(pasta / "Save_001/calling.json"));
    auto d = s.carregar();
    ASSERT_TRUE(d);
    World w2 = naCoroa();
    w2.aplicar(*d);
    EXPECT_EQ(w2.chamado.id, "cacar");
    EXPECT_EQ(w2.chamado.alvo, w.chamado.alvo);
    EXPECT_EQ(w2.chamado.proximo, 77);
    EXPECT_TRUE(w2.chamado.fez("obra", "farol"));
    w2.entrarRegiao(w2.chamado.alvo, dados().chamados.brasa(w2.chamado.alvo)->tile, Direcao::Cima);
    EXPECT_TRUE(achar(w2, dados().chamados.brasa(w2.chamado.alvo)->inimigo) != entt::null) << "a brasa volta com o save";
    // v18: sem calling.json, a escolha espera por quem já está na Coroa
    std::filesystem::remove(pasta / "Save_001/calling.json");
    auto meta = *ke::fs::lerTexto(pasta / "Save_001/metadata.json");
    const std::string atual = "\"versao_formato\": " + std::to_string(VERSAO_SAVE);
    meta.replace(meta.find(atual), atual.size(), "\"versao_formato\": 18");
    ke::fs::gravarTextoSeguro(pasta / "Save_001/metadata.json", meta);
    d = s.carregar();
    ASSERT_TRUE(d);
    World w3 = naCoroa();
    w3.aplicar(*d);
    EXPECT_TRUE(w3.chamado.id.empty());
    EXPECT_EQ(w3.chamadosOferecidos().size(), 2u);
    std::filesystem::remove_all(pasta);
}