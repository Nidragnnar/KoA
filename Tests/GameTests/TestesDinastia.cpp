// 1.38: o fim da dinastia (o eco que se cala, o livro da família), a herança que funda outra e o save v21
#include <gtest/gtest.h>

#include "Engine/Platform/FileSystem.h"
#include "Game/Data/Genero.h"
#include "Game/Exploration/Components.h"
#include "Game/Save/ResumoSave.h"
#include "Game/World/World.h"

using namespace koa;
namespace fs = std::filesystem;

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

World novo() {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    return w;
}

int por(World& w, const std::string& nome, int pai, std::vector<std::string> tracos, int reinou = 0) {
    Membro m;
    m.id = w.linhagem.proximoId++;
    m.nome = nome;
    m.genitor = pai;
    m.tracos = std::move(tracos);
    m.nasceu = 1;
    m.adulto = true;
    m.reinou = reinou;
    w.linhagem.membros.push_back(m);
    return m.id;
}

// Coroa Eterna, três reinados (Aren, Joren, Petra) e dois chamados cumpridos; Petra termina a grande obra
World terceiroReinado() {
    World w = novo();
    for (int e = 1; e <= 3; ++e) w.marcar("era:" + std::to_string(e), "", true);
    w.reino.eraConquistada = 3;
    w.marcar("final:unir", "", true);
    w.marcar("era:coroa_eterna", "Coroa", true);
    w.linhagem.membro(1)->vivo = false;
    const int joren = por(w, "Joren", 1, {"sabio"}, 2);
    w.linhagem.membro(por(w, "Davan", 1, {"carismatico"}))->destino = "aldeia:pedra_alta";
    const int petra = por(w, "Petra", joren, {"valente", "sabio"}, 3);
    w.linhagem.membro(joren)->vivo = false;
    w.relogio.dia = 60;
    w.linhagem.reinado = 2;
    w.marcar("sucessao:2", "Joren", true);
    w.relogio.dia = 95;
    w.linhagem.reinado = 3;
    w.marcar("sucessao:3", "Petra", true);
    w.linhagem.atual = petra;
    w.linhagem.inicioReinado = 95;
    w.relogio.dia = 120;
    w.chamado.feitos = {{"cacar", "floresta", 1}, {"unir", "", 2}};
    w.tirarEventos();
    return w;
}

void completar(World& w) {
    w.chamado.feitos.push_back({"obra", dados().chamados.obras.front(), w.linhagem.reinado});
    w.dormir(false);  // a noite confere
}

}

TEST(Dinastia, OTerceiroChamadoCalaOEco) {
    World w = terceiroReinado();
    w.dormir(false);
    EXPECT_FALSE(w.dinastiaCompleta()) << "dois não bastam";
    EXPECT_GT(w.forcaDoEco(), 0.0f);
    completar(w);
    ASSERT_TRUE(w.dinastiaCompleta());
    EXPECT_FLOAT_EQ(w.forcaDoEco(), 0.0f);
    EXPECT_EQ(std::ranges::count(w.cronicas, std::string("dinastia:completa"), &EntradaCronica::marco), 1);
    w.dormir(false);
    EXPECT_EQ(std::ranges::count(w.cronicas, std::string("dinastia:completa"), &EntradaCronica::marco), 1) << "uma vez só";
    // Quem segue reinando ainda recebe chamados, mas não há mais brasa para caçar
    for (const OpcaoChamado& o : w.chamadosOferecidos()) EXPECT_NE(o.id, "cacar");
}

// Um save com os três já cumpridos fecha o livro ao carregar
TEST(Dinastia, OSaveComTresChamadosFechaAoCarregar) {
    World w = terceiroReinado();
    w.chamado.feitos.push_back({"obra", dados().chamados.obras.front(), 3});
    World w2 = novo();
    w2.aplicar(w.capturar());
    EXPECT_TRUE(w2.dinastiaCompleta());
}

// O caminho do jogo: a brasa vencida cumpre o terceiro chamado na hora, sem esperar a noite
TEST(Dinastia, VencerABrasaFechaOLivroNaHora) {
    World w = terceiroReinado();
    ASSERT_TRUE(w.aceitarChamado("cacar"));  // Petra é valente
    const BrasaDef& b = *dados().chamados.brasa(w.chamado.alvo);
    w.entrarRegiao(b.regiao, b.tile + glm::ivec2(0, 1), Direcao::Cima);
    entt::entity alvo = entt::null;
    for (auto [e, i] : w.reg.view<const Inimigo>().each())
        if (i.tipo == b.inimigo) alvo = e;
    ASSERT_TRUE(alvo != entt::null);
    w.reg.get<Inimigo>(alvo).vida = 1;
    w.jogador.pos = w.reg.get<Posicao>(alvo).v + glm::vec2(0, 14);
    w.jogador.dir = Direcao::Cima;
    w.golpearComEspada();
    EXPECT_EQ(w.chamado.feitos.size(), 3u);
    EXPECT_TRUE(w.dinastiaCompleta());
    EXPECT_FLOAT_EQ(w.forcaDoEco(), 0.0f);
}

TEST(Dinastia, SemCoroaNaoHaFim) {
    World w = novo();
    w.chamado.feitos = {{"cacar", "floresta", 1}, {"unir", "", 2}, {"obra", "farol", 3}};
    w.dormir(false);
    EXPECT_FALSE(w.dinastiaCompleta());
}

TEST(Dinastia, OLivroTemUmaPaginaPorReinado) {
    World w = terceiroReinado();
    completar(w);
    const auto livro = w.historiaDaDinastia();
    ASSERT_EQ(livro.size(), 5u) << "capa, três reinados e o fecho";
    EXPECT_EQ(livro[0].rei, 0);
    EXPECT_NE(livro[0].titulo.find(w.reis().front()->nome), std::string::npos);
    EXPECT_EQ(livro[2].titulo, "Joren");
    EXPECT_EQ(livro[2].periodo, "2º reinado, do dia 60 ao 95");
    EXPECT_EQ(livro[2].chamado, "unir");
    EXPECT_EQ(livro[3].titulo, "Petra");
    EXPECT_EQ(livro[3].chamado, "obra");
    auto tem = [&](int pagina, const std::string& t) {
        return std::ranges::any_of(livro[pagina].linhas, [&](const std::string& l) { return l.find(t) != std::string::npos; });
    };
    EXPECT_TRUE(tem(1, "Filhos: Joren e Davan."));
    EXPECT_TRUE(tem(2, "Filha: Petra."));
    EXPECT_TRUE(tem(2, "Davan governou " + dados().mundo.aldeia("pedra_alta")->nome));
    EXPECT_TRUE(tem(4, dados().dinastia.fechos.at("unir")));
    for (const PaginaHistoria& p : livro) {
        EXPECT_FALSE(p.linhas.empty()) << p.titulo;
        for (const std::string& l : p.linhas) EXPECT_EQ(l.find_first_of("{}|"), std::string::npos) << l;
    }
    // Um save antigo sem o dia da sucessão não inventa datas
    std::erase_if(w.cronicas, [](const EntradaCronica& c) { return c.marco == "sucessao:2"; });
    EXPECT_EQ(w.historiaDaDinastia()[2].periodo, "2º reinado");
}

TEST(Dinastia, TodoFinalTemFecho) {
    for (const auto& f : dados().coroa.finais) EXPECT_TRUE(dados().dinastia.fechos.contains(f.first)) << f.first;
    for (const std::string& id : dados().dinastia.naoLevar) EXPECT_TRUE(dados().guilda.reliquia(id)) << id;
}

TEST(Dinastia, AHerancaPassaParaONovoReino) {
    World w = terceiroReinado();
    completar(w);
    for (const char* r : {"mapa_torre", "lamina_hadrian", "coroa_ferro"}) w.ganharReliquia(r);
    const auto levar = w.reliquiasParaLevar();
    EXPECT_EQ(levar, (std::vector<std::string>{"lamina_hadrian", "coroa_ferro"})) << "o mapa da Torre precisa ser achado de novo";
    w.brasao.lema = 1;
    w.brasaoCriado = true;
    const Heranca h = w.prepararHeranca(w.linhagem.atual, "lamina_hadrian");
    EXPECT_EQ(h.nome, "Petra");
    EXPECT_EQ(h.numero, 2);
    ASSERT_EQ(h.antes.size(), 1u);
    EXPECT_EQ(h.antes[0].reinados, 3);
    EXPECT_TRUE(w.prepararHeranca(w.linhagem.atual, "mapa_torre").reliquia.empty());

    World n = novo();
    n.fundarDinastia(h);
    EXPECT_EQ(n.herdeiro().nome, "Petra");
    EXPECT_EQ(n.herdeiro().tracos, h.tracos);
    EXPECT_EQ(n.linhagem.membros.size(), 1u) << "a família nova começa do zero";
    EXPECT_EQ(n.linhagem.reinado, 1);
    EXPECT_EQ(n.relogio.dia, 1);
    EXPECT_FALSE(n.coroaEterna());
    EXPECT_FALSE(n.dinastiaCompleta());
    EXPECT_TRUE(n.brasao == w.brasao);
    EXPECT_TRUE(n.brasaoCriado);
    EXPECT_EQ(n.jogador.vida, n.jogador.vidaMax);
    // A herança rende sem guilda e sem ocupar lugar
    EXPECT_EQ(n.efeitosReliquias().dano, dados().guilda.reliquia("lamina_hadrian")->efeitos.dano);
    EXPECT_EQ(n.reliquiasExpostas(), 0);
    // As primeiras páginas já falam dela
    ASSERT_GE(n.cronicas.size(), 2u);
    EXPECT_EQ(n.cronicas[0].marco, "chegada");
    EXPECT_EQ(n.cronicas[1].marco, "dinastia:2");
    EXPECT_TRUE(n.cronicas[1].texto.find("Ela voltou") != std::string::npos) << n.cronicas[1].texto;
    for (const std::string& t : n.textoDaVolta()) EXPECT_EQ(t.find_first_of("{}|"), std::string::npos) << t;
    // Duas dinastias depois, a memória continua
    EXPECT_EQ(n.prepararHeranca(1, "").antes.size(), 2u);
    EXPECT_EQ(n.prepararHeranca(1, "").numero, 3);
}

TEST(Dinastia, AMaldicaoVaiJuntoSeNaoForPurificada) {
    World w = terceiroReinado();
    w.ganharReliquia("coroa_ferro");
    World suja = novo(), limpa = novo();
    suja.fundarDinastia(w.prepararHeranca(1, "coroa_ferro"));
    std::ranges::find(w.reliquias, std::string("coroa_ferro"), &EstadoReliquia::id)->purificada = true;
    limpa.fundarDinastia(w.prepararHeranca(1, "coroa_ferro"));
    EXPECT_FALSE(suja.estadoReliquia("coroa_ferro")->purificada);
    EXPECT_TRUE(suja.estadoReliquia("coroa_ferro")->conhecida) << "ninguém leva a maldição sem saber";
    EXPECT_TRUE(limpa.estadoReliquia("coroa_ferro")->purificada);
}

TEST(Dinastia, OSaveGuardaADinastiaEOV20Abre) {
    const auto pasta = fs::temp_directory_path() / "koa_dinastia";
    fs::remove_all(pasta);
    World w = terceiroReinado();
    w.ganharReliquia("lamina_hadrian");
    World n = novo();
    n.fundarDinastia(w.prepararHeranca(1, "lamina_hadrian"));
    SaveSystem s(pasta);
    ASSERT_TRUE(s.salvar(n.capturar()));
    auto d = s.carregar();
    ASSERT_TRUE(d);
    World w2 = novo();
    w2.aplicar(*d);
    EXPECT_EQ(w2.dinastia.numero, 2);
    EXPECT_EQ(w2.dinastia.reliquia, "lamina_hadrian");
    ASSERT_EQ(w2.dinastia.antes.size(), 1u);
    EXPECT_EQ(w2.dinastia.antes[0].ultimo, "Petra");
    EXPECT_EQ(w2.dinastia.antes[0].final, "unir");
    EXPECT_NE(resumirSlot(s, "Save_001").texto.find("2ª dinastia"), std::string::npos);
    // v20: sem os campos, é a primeira dinastia
    ASSERT_TRUE(ke::fs::copiarPasta(fs::path(PASTA_FIXTURES) / "saves/v20/Save_001", pasta / "Save_002"));
    d = s.carregar("Save_002");
    ASSERT_TRUE(d);
    World w3 = novo();
    w3.aplicar(*d);
    EXPECT_EQ(w3.dinastia.numero, 1);
    EXPECT_TRUE(w3.dinastia.reliquia.empty() && w3.dinastia.antes.empty());
    fs::remove_all(pasta);
}

TEST(Dinastia, ArquivarNuncaApagaUmaCopia) {
    const auto pasta = fs::temp_directory_path() / "koa_arquivo";
    fs::remove_all(pasta);
    SaveSystem s(pasta);
    EXPECT_TRUE(s.arquivar("Save_001").empty()) << "nada para guardar";
    World w = novo();
    w.relogio.dia = 7;
    ASSERT_TRUE(s.salvar(w.capturar()));
    EXPECT_EQ(s.arquivar("Save_001"), "Save_001_001");
    w.relogio.dia = 8;
    ASSERT_TRUE(s.salvar(w.capturar()));
    EXPECT_EQ(s.arquivar("Save_001"), "Save_001_002");
    SaveSystem a(pasta / "Arquivo");
    ASSERT_TRUE(a.carregar("Save_001_001") && a.carregar("Save_001_002"));
    EXPECT_EQ(a.carregar("Save_001_001")->dia, 7);
    EXPECT_EQ(a.carregar("Save_001_002")->dia, 8);
    EXPECT_EQ(s.carregar("Save_001")->dia, 8) << "o original fica onde estava";
    fs::remove_all(pasta);
}
