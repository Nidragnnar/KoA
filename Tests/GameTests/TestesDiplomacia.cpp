// 1.39: elfos e tribos do norte, presentes, os conflitos entre os povos e o emissário na praça; save v22
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <set>

#include <glm/geometric.hpp>

#include "Game/Exploration/Components.h"
#include "Game/Save/SaveSystem.h"
#include "Game/World/World.h"

using namespace koa;

namespace {

constexpr int LADO = 16;

const GameData& dados() {
    static const GameData d = [] {
        GameData g;
        std::string erro;
        EXPECT_TRUE(g.carregar(PASTA_DATA, &erro)) << erro;
        return g;
    }();
    return d;
}

World vilarejo() {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 2000);
    w.inventario.definir("cristal", 50);
    return w;
}

// A estrada limpa: as aldeias, os elfos e as tribos aparecem
World comEstrada() {
    World w = vilarejo();
    w.visitadas.insert("floresta");
    w.marcar("missao:limpar_estrada", "", true);
    return w;
}

World emGuerra(const std::string& id) {
    World w = comEstrada();
    w.diplomacia.conflito = {id, w.relogio.dia, w.relogio.dia + dados().diplomacia.dura, 0.0f, "", 0};
    w.diplomacia.proximaVisita = 999;
    return w;
}

void visita(World& w, const std::string& povo, const std::string& motivo) {
    w.diplomacia.visita = {povo, motivo, w.relogio.dia, false};
    w.relogio.minutos = 10 * 60;
    w.sincronizarEmissario();
}

const Posicao* emissario(World& w) {
    const auto v = w.reg.view<Posicao, Emissario>();
    return v.begin() == v.end() ? nullptr : &w.reg.get<Posicao>(*v.begin());
}

const OpcaoAudiencia& opcao(const Audiencia& a, const std::string& id) {
    const auto it = std::ranges::find(a.opcoes, id, &OpcaoAudiencia::id);
    EXPECT_NE(it, a.opcoes.end()) << id;
    return *it;
}

}

TEST(Diplomacia, OsDadosFecham) {
    const DadosDiplomacia& d = dados().diplomacia;
    EXPECT_GE(d.conflitos.size(), 4u);
    std::set<std::string> brigam;
    for (const ConflitoDef& c : d.conflitos) brigam.insert(c.a), brigam.insert(c.b);
    EXPECT_EQ(brigam.size(), dados().faccoes.faccoes.size()) << "todo povo aparece em algum conflito";
    EXPECT_EQ(d.motivos.back().quando, "sempre") << "sempre há um motivo";
    for (const MotivoVisita& m : d.motivos) {
        SCOPED_TRACE(m.id);
        EXPECT_TRUE(std::ranges::any_of(m.opcoes, [](const OpcaoVisita& o) { return o.custo.empty() && o.custoPovo == 0 && o.acao.empty() && o.seguranca == 0; }))
            << "quem não tem nada também responde";
        for (const FaccaoDef& f : dados().faccoes.faccoes) EXPECT_FALSE(m.falaDe(f.id).empty()) << f.id;
    }
    for (const FaccaoDef& f : dados().faccoes.faccoes) {
        SCOPED_TRACE(f.id);
        EXPECT_FALSE(f.pede.empty());
        EXPECT_FALSE(f.oferta.empty());
        EXPECT_FALSE(f.lar.empty());
        EXPECT_TRUE(dados().mundo.lugar("povo:" + f.id)) << "falta no mapa das Terras";
    }
}

TEST(Diplomacia, ElfosETribosChegamComAEstrada) {
    World w = vilarejo();
    EXPECT_EQ(w.povosConhecidos().size(), 3u);
    EXPECT_FALSE(w.povoConhecido("elfos"));
    EXPECT_FALSE(w.podeAssinar("trilha_branca").empty());
    w.mudarRelacao("elfos", 200.0f);
    EXPECT_FALSE(w.marcos.contains("aliado:elfos")) << "quem ainda não apareceu não vira aliado";
    EXPECT_EQ(std::ranges::count_if(w.lugaresDoMapa(), [](const std::string& l) { return l.starts_with("povo:"); }), 0);
    World q = comEstrada();
    EXPECT_EQ(q.povosConhecidos().size(), 5u);
    EXPECT_EQ(std::ranges::count_if(q.lugaresDoMapa(), [](const std::string& l) { return l.starts_with("povo:"); }), 5);
}

TEST(Diplomacia, PresenteUmaVezPorSemana) {
    World w = comEstrada();
    const float antes = w.relacaoCom("elfos");
    const int ouro = w.inventario.quantidade("ouro");
    ASSERT_TRUE(w.agirNoPovo("presente", "elfos"));
    EXPECT_FLOAT_EQ(w.relacaoCom("elfos"), antes + dados().diplomacia.ganhoPresente);
    EXPECT_EQ(w.inventario.quantidade("ouro"), ouro - 30);
    EXPECT_FALSE(w.agirNoPovo("presente", "elfos"));
    EXPECT_TRUE(w.agirNoPovo("presente", "tribos")) << "cada povo tem a sua conta";
    w.relogio.dia += dados().diplomacia.intervaloPresente;
    EXPECT_EQ(w.podeAgirNoPovo("presente", "elfos"), "");
    w.inventario.definir("ouro", 0);
    EXPECT_FALSE(w.agirNoPovo("presente", "elfos"));
    // Pelo mapa das Terras
    w.inventario.definir("ouro", 500);
    const auto ordens = w.ordensEm("povo:elfos");
    ASSERT_FALSE(ordens.empty());
    EXPECT_EQ(ordens[0].acao, "presente");
    EXPECT_TRUE(w.cumprirOrdem(ordens[0], "povo:elfos"));
}

TEST(Diplomacia, OsConflitosComecamETerminam) {
    World w = comEstrada();
    std::set<std::string> vistos;
    std::string anterior;
    int emPaz = 0;
    for (int k = 0; k < 90; ++k) {
        w.inventario.definir("comida", 500);
        w.dormir(false);
        const std::string id = w.diplomacia.conflito.id;
        if (id.empty()) ++emPaz;
        else if (id != anterior) {
            EXPECT_NE(id, w.diplomacia.ultimoConflito) << "nunca o mesmo duas vezes seguidas";
            vistos.insert(id);
        }
        EXPECT_LE(std::abs(w.diplomacia.conflito.balanca), 100.0f);
        if (!id.empty()) EXPECT_LE(w.relogio.dia, w.diplomacia.conflito.fim);
        anterior = id;
    }
    EXPECT_GE(vistos.size(), 2u);
    EXPECT_GT(emPaz, 40) << "há mais paz do que guerra";
    EXPECT_TRUE(std::ranges::any_of(w.marcos, [](const std::string& m) { return m.starts_with("conflito:"); })) << "o fim vai para as Crônicas";
}

TEST(Diplomacia, SemAEstradaNinguemBrigaNemVisita) {
    World w = vilarejo();
    for (int k = 0; k < 15; ++k) w.dormir(false);
    EXPECT_TRUE(w.diplomacia.conflito.id.empty());
    EXPECT_TRUE(w.diplomacia.visita.povo.empty());
}

TEST(Diplomacia, AEsquadraLutaPorUmLado) {
    World w = emGuerra("bosque");
    w.esquadras.push_back({1, "lanceiros", "Lobos", "reserva", 8, 3});
    const auto ordens = w.ordensEm("povo:elfos");
    const auto luta = std::ranges::find_if(ordens, [](const World::OrdemMapa& o) { return o.posto == "guerra:elfos"; });
    ASSERT_NE(luta, ordens.end());
    ASSERT_TRUE(w.cumprirOrdem(*luta, "povo:elfos"));
    EXPECT_EQ(w.esquadras[0].posto, "guerra:elfos");
    const float elfos = w.relacaoCom("elfos"), anoes = w.relacaoCom("anoes");
    EXPECT_TRUE(w.lutaDoConflito(w.forcaDaEsquadra(w.esquadras[0])).vitoria) << "8 lanceiros treinados dão conta";
    std::vector<Noticia> n;
    ++w.relogio.dia;
    w.noiteDosConflitos(n);
    EXPECT_FLOAT_EQ(w.relacaoCom("elfos"), elfos + dados().diplomacia.relacaoApoio);
    EXPECT_FLOAT_EQ(w.relacaoCom("anoes"), anoes - dados().diplomacia.magoaApoio);
    EXPECT_GE(w.diplomacia.conflito.balanca, dados().diplomacia.vitoria - dados().diplomacia.sorte);
    EXPECT_GT(w.vantagemDe("elfos"), 0.5f);
    EXPECT_FLOAT_EQ(w.vantagemDe("elfos") + w.vantagemDe("anoes"), 1.0f);
    ++w.relogio.dia;
    w.noiteDosConflitos(n);
    EXPECT_FLOAT_EQ(w.relacaoCom("anoes"), anoes - dados().diplomacia.magoaApoio) << "a mágoa conta uma vez";
    for (int k = 0; k < 6 && !w.diplomacia.conflito.id.empty(); ++k) ++w.relogio.dia, w.noiteDosConflitos(n);
    EXPECT_TRUE(w.diplomacia.conflito.id.empty());
    EXPECT_FLOAT_EQ(w.relacaoCom("elfos"), elfos + dados().diplomacia.relacaoApoio + dados().diplomacia.fimVenceu) << "os elfos venceram com a ajuda";
    EXPECT_EQ(w.esquadras[0].posto, "reserva") << "a esquadra volta para casa";
    EXPECT_TRUE(w.marcos.contains("conflito:bosque"));
}

TEST(Diplomacia, SuprimentosEMediacao) {
    World w = emGuerra("totens");
    EXPECT_FALSE(w.podeAgirNoPovo("suprimentos", "elfos").empty()) << "os elfos não estão nesta guerra";
    ASSERT_TRUE(w.agirNoPovo("suprimentos", "culto"));
    EXPECT_FLOAT_EQ(w.diplomacia.conflito.balanca, -dados().diplomacia.balancaSuprimentos) << "o Culto é o lado b";
    EXPECT_FALSE(w.agirNoPovo("suprimentos", "culto")) << "uma vez por dia";
    w.mudarRelacao("culto", 30.0f - w.relacaoCom("culto"));
    w.mudarRelacao("tribos", 0.0f - w.relacaoCom("tribos"));
    EXPECT_FALSE(w.agirNoPovo("mediar", "culto")) << "as tribos ainda não confiam";
    w.mudarRelacao("tribos", 20.0f);
    ASSERT_TRUE(w.agirNoPovo("mediar", "culto"));
    EXPECT_TRUE(w.diplomacia.conflito.id.empty());
    EXPECT_FLOAT_EQ(w.relacaoCom("tribos"), 28.0f);
    EXPECT_FLOAT_EQ(w.relacaoCom("culto"), 38.0f);
    EXPECT_TRUE(w.rivalNoConflito("culto").empty());
}

TEST(Diplomacia, OsEmissariosVemUmDeCadaVez) {
    World w = comEstrada();
    std::map<std::string, int> vezes;
    int esperou = 0;
    for (int k = 0; k < 45; ++k) {
        w.inventario.definir("comida", 500);
        w.dormir(false);
        if (!w.visitaHoje()) continue;
        const Audiencia a = w.audiencia();
        ASSERT_FALSE(a.povo.empty());
        ASSERT_FALSE(a.opcoes.empty());
        EXPECT_EQ(a.texto.find('{'), std::string::npos) << a.texto;
        for (const OpcaoAudiencia& o : a.opcoes) EXPECT_EQ((o.nome + o.efeito + o.resposta).find('{'), std::string::npos) << o.nome;
        if (++vezes[a.povo] == 1) EXPECT_EQ(w.diplomacia.visita.motivo, "saudacao") << "a primeira vez é para se apresentar";
        const auto it = std::ranges::find_if(a.opcoes, [](const OpcaoAudiencia& o) { return o.falta.empty(); });
        ASSERT_NE(it, a.opcoes.end());
        if (k % 5 == 0) ++esperou;
        else EXPECT_FALSE(w.responderAudiencia(it->id).empty()) << it->id;
    }
    EXPECT_EQ(vezes.size(), 5u) << "todos os povos vieram";
    EXPECT_GT(esperou, 0);
}

TEST(Diplomacia, AsRespostasPesam) {
    World w = comEstrada();
    visita(w, "tribos", "saudacao");
    const float antes = w.relacaoCom("tribos");
    const int comida = w.inventario.quantidade("comida");
    EXPECT_EQ(w.responderAudiencia("nao_existe"), "");
    EXPECT_FALSE(w.responderAudiencia("banquete").empty());
    EXPECT_FLOAT_EQ(w.relacaoCom("tribos"), antes + 8.0f);
    EXPECT_EQ(w.inventario.quantidade("comida"), comida - 25);
    EXPECT_TRUE(w.audiencia().respondida);
    EXPECT_EQ(w.responderAudiencia("banquete"), "") << "só uma vez";
    EXPECT_TRUE(w.marcos.contains("recebeu:tribos"));
    // Sem recursos, a opção diz o que falta
    World p = comEstrada();
    p.inventario.definir("comida", 0);
    visita(p, "elfos", "saudacao");
    EXPECT_FALSE(opcao(p.audiencia(), "banquete").falta.empty());
    EXPECT_EQ(p.responderAudiencia("banquete"), "");
    EXPECT_TRUE(opcao(p.audiencia(), "ouvir").custo.empty()) << "de graça é sem custo nenhum na tela";
    EXPECT_FALSE(p.responderAudiencia("ouvir").empty());
    // O tratado assinado ali mesmo
    World t = comEstrada();
    t.mudarRelacao("anoes", 40.0f - t.relacaoCom("anoes"));
    visita(t, "anoes", "tratado");
    const TratadoDef* oferta = t.tratadoOferecido("anoes");
    ASSERT_TRUE(oferta);
    EXPECT_NE(t.audiencia().texto.find(oferta->nome), std::string::npos);
    EXPECT_FALSE(t.responderAudiencia("assinar").empty());
    EXPECT_TRUE(t.tratados.contains(oferta->id));
    // Os suprimentos do pedido contam na guerra
    World g = emGuerra("bosque");
    visita(g, "elfos", "apoio");
    EXPECT_FALSE(g.responderAudiencia("suprimentos").empty());
    EXPECT_FLOAT_EQ(g.diplomacia.conflito.balanca, dados().diplomacia.balancaSuprimentos);
    EXPECT_EQ(g.diplomacia.conflito.apoio, "elfos");
}

TEST(Diplomacia, QuemNaoERecebidoVaiEmboraSentido) {
    World w = comEstrada();
    visita(w, "ordem", "saudacao");
    w.diplomacia.proximaVisita = 999;
    const float antes = w.relacaoCom("ordem");
    ++w.relogio.dia;
    std::vector<std::string> notas;
    w.manhaDaVisita(notas);
    EXPECT_FLOAT_EQ(w.relacaoCom("ordem"), antes - dados().diplomacia.ignorar);
    ASSERT_EQ(notas.size(), 1u);
    EXPECT_FALSE(w.visitaHoje());
    EXPECT_TRUE(w.audiencia().povo.empty());
}

TEST(Diplomacia, OEmissarioAndaAteAPracaEVaiEmbora) {
    World w = comEstrada();
    const DadosDiplomacia& d = dados().diplomacia;
    w.diplomacia.visita = {"elfos", "saudacao", w.relogio.dia, false};
    w.relogio.minutos = static_cast<float>(d.chega) + 1;
    w.sincronizarEmissario();
    ASSERT_TRUE(emissario(w));
    const glm::vec2 praca{d.lugar.x * LADO + LADO / 2.0f, d.lugar.y * LADO + 12.0f};
    EXPECT_GT(glm::distance(emissario(w)->v, praca), 200.0f) << "chega pela estrada";
    w.relogio.parado = true;
    for (int k = 0; k < 60 * 40 && glm::distance(emissario(w)->v, praca) > 6.0f; ++k) w.passo(1.0f / 60, {});
    EXPECT_LT(glm::distance(emissario(w)->v, praca), 6.0f) << "a praça tem caminho desde a estrada";
    // O herói chega perto: E abre a audiência
    w.jogador.pos = praca + glm::vec2(0, 14);
    w.jogador.dir = Direcao::Cima;
    w.passo(1.0f / 60, {});
    EXPECT_EQ(w.alvo().tipo, TipoInteracao::Receber);
    // De tardinha, volta pela mesma estrada e some
    w.relogio.minutos = static_cast<float>(d.sai) + 1;
    for (int k = 0; k < 60 * 40 && emissario(w); ++k) w.passo(1.0f / 60, {});
    EXPECT_FALSE(emissario(w));
}

TEST(Diplomacia, OSaveGuardaTudo) {
    const auto pasta = std::filesystem::temp_directory_path() / "koa_testes_diplomacia";
    std::filesystem::remove_all(pasta);
    SaveSystem s(pasta);
    World w = emGuerra("cervos");
    w.esquadras.push_back({1, "lanceiros", "Lobos", "guerra:tribos", 6, 1});
    ASSERT_TRUE(w.agirNoPovo("suprimentos", "tribos"));
    ASSERT_TRUE(w.agirNoPovo("presente", "ordem"));
    visita(w, "culto", "pedido");
    w.diplomacia.ultimoConflito = "bosque";
    ASSERT_TRUE(s.salvar(w.capturar()));
    std::string erro;
    const auto d = s.carregar("Save_001", &erro);
    ASSERT_TRUE(d) << erro;
    World v = vilarejo();
    v.aplicar(*d);
    EXPECT_EQ(v.diplomacia.conflito.id, "cervos");
    EXPECT_FLOAT_EQ(v.diplomacia.conflito.balanca, w.diplomacia.conflito.balanca);
    EXPECT_EQ(v.diplomacia.conflito.apoio, "tribos");
    EXPECT_EQ(v.diplomacia.conflito.suprimentosDia, w.relogio.dia);
    EXPECT_EQ(v.diplomacia.ultimoConflito, "bosque");
    EXPECT_EQ(v.diplomacia.visita.povo, "culto");
    EXPECT_EQ(v.diplomacia.proximaVisita, 999);
    EXPECT_FALSE(v.podeAgirNoPovo("presente", "ordem").empty());
    ASSERT_EQ(v.esquadras.size(), 1u);
    EXPECT_EQ(v.esquadras[0].posto, "guerra:tribos");
    EXPECT_TRUE(emissario(v)) << "quem carrega de dia já o acha na praça";
    std::filesystem::remove_all(pasta);
}
