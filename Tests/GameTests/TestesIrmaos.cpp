// 1.37: o destino de quem não herda a coroa (aldeia, esquadra, vizinhos, guilda), a mágoa, a disputa na sucessão e o save v20
#include <gtest/gtest.h>

#include "Engine/Platform/FileSystem.h"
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

int por(World& w, const std::string& nome, int pai, std::vector<std::string> tracos, bool adulto = true) {
    Membro m;
    m.id = w.linhagem.proximoId++;
    m.nome = nome;
    m.genitor = pai;
    m.tracos = std::move(tracos);
    m.nasceu = w.relogio.dia;
    m.adulto = adulto;
    w.linhagem.membros.push_back(m);
    return m.id;
}

// Segundo reinado: Joren reina, Petra e Davan são os irmãos, Selma é a filha
struct Familia {
    World w;
    int joren = 0, petra = 0, davan = 0, selma = 0;
};

Familia familia(std::vector<std::string> tracosPetra = {"valente"}, std::vector<std::string> tracosDavan = {"sabio"}) {
    Familia f;
    std::string erro;
    EXPECT_TRUE(f.w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) f.w.inventario.definir(r, 3000);
    f.joren = por(f.w, "Joren", 1, {"sabio"});
    f.petra = por(f.w, "Petra", 1, std::move(tracosPetra));
    f.davan = por(f.w, "Davan", 1, std::move(tracosDavan));
    f.selma = por(f.w, "Selma", f.joren, {"valente"});
    f.w.linhagem.membro(1)->vivo = false;
    f.w.linhagem.membro(f.joren)->reinou = 2;
    f.w.linhagem.atual = f.joren;
    f.w.linhagem.reinado = 2;
    f.w.marcar(dados().mundo.requer, "", true);
    return f;
}

void esquadraNova(World& w) {
    if (!w.guardaDisponivel()) w.alas.push_back(dados().guarda.requerAla);
    ASSERT_TRUE(w.formarEsquadra(dados().guarda.tipos.front().id));
}

std::vector<std::string> noite(World& w) {
    std::vector<std::string> notas;
    ++w.relogio.dia;
    w.noiteDosIrmaos(notas);
    return notas;
}

bool tem(const std::vector<std::string>& v, const std::string& trecho) {
    return std::ranges::any_of(v, [&](const std::string& n) { return n.find(trecho) != std::string::npos; });
}

}

TEST(Irmaos, SoOsIrmaosDeQuemReina) {
    Familia f = familia();
    EXPECT_EQ(f.w.irmaosDoReinado().size(), 2u);
    EXPECT_TRUE(f.w.irmao(f.petra));
    EXPECT_FALSE(f.w.irmao(f.joren)) << "quem reina não é irmão de si";
    EXPECT_FALSE(f.w.irmao(f.selma)) << "filha não é irmã";
    EXPECT_FALSE(f.w.destinar(f.selma, "guilda"));
    World novo;
    ASSERT_TRUE(novo.carregar(dados(), PASTA_DATA, nullptr));
    EXPECT_TRUE(novo.irmaosDoReinado().empty()) << "o fundador não tem irmãos";
    // Toda vocação aponta para um traço que existe (e cada destino tem alguma)
    EXPECT_EQ(dados().linhagem.irmaos.vocacoes.size(), 4u);
}

TEST(Irmaos, GovernarUmaAldeia) {
    Familia f = familia({"frugal"});
    World& w = f.w;
    EXPECT_FALSE(w.destinar(f.petra, "aldeia:nenhuma"));
    ASSERT_TRUE(w.destinar(f.petra, "aldeia:pedra_alta"));
    EXPECT_EQ(w.irmaoEm("aldeia:pedra_alta")->id, f.petra);
    EXPECT_EQ(w.situacaoDoIrmao(*w.irmao(f.petra)), "governa Pedra Alta");
    EXPECT_FALSE(w.podeDestinar(f.davan, "aldeia:pedra_alta").empty()) << "uma aldeia, um governo";
    EXPECT_FALSE(w.podeDestinar(f.petra, "aldeia:vau_cinzento").empty()) << "não troca de lugar no dia seguinte";
    w.mundoVivo.aldeias["pedra_alta"].prosperidade = 40.0f;
    const int ouro = w.inventario.quantidade("ouro");
    const DadosIrmaos& d = dados().linhagem.irmaos;
    for (int i = 0; i < d.tributoDias; ++i) noite(w);
    EXPECT_NEAR(w.mundoVivo.aldeias["pedra_alta"].prosperidade, 40.0f + d.tributoDias * d.prosperidadeVocacao, 0.01f) << "frugal: vocação";
    EXPECT_EQ(w.inventario.quantidade("ouro"), ouro + d.tributoVocacao);
    EXPECT_TRUE(w.podeDestinar(f.petra, "aldeia:vau_cinzento").empty()) << "depois de uma semana, pode mudar";
    // Abandonada: volta para casa
    w.mundoVivo.aldeias["pedra_alta"].sumiu = true;
    EXPECT_TRUE(tem(noite(w), "voltou para casa"));
    EXPECT_TRUE(w.irmao(f.petra)->destino.empty());
}

TEST(Irmaos, ComandarUmaEsquadra) {
    Familia f = familia({"valente"}, {"sabio"});
    World& w = f.w;
    EXPECT_FALSE(w.destinar(f.petra, "esquadra:1")) << "sem esquadra";
    esquadraNova(w);
    const std::string id = "esquadra:" + std::to_string(w.esquadras.front().id);
    const float antes = w.forcaDaEsquadra(w.esquadras.front());
    const DadosIrmaos& d = dados().linhagem.irmaos;
    ASSERT_TRUE(w.destinar(f.petra, id));
    EXPECT_NEAR(w.forcaDaEsquadra(w.esquadras.front()), antes * (1.0f + d.comandoVocacao), 0.01f);
    // Dispensar a esquadra devolve quem a comandava, que pode ter outro destino na hora
    ASSERT_TRUE(w.dispensarEsquadra(w.esquadras.front().id));
    EXPECT_TRUE(w.irmao(f.petra)->destino.empty());
    esquadraNova(w);
    ASSERT_TRUE(w.destinar(f.davan, "esquadra:" + std::to_string(w.esquadras.front().id)));
    EXPECT_NEAR(w.forcaDaEsquadra(w.esquadras.front()), antes * (1.0f + d.comando), 0.01f) << "sem vocação";
}

TEST(Irmaos, CasarComUmVizinho) {
    Familia f = familia({"forte"});
    World& w = f.w;
    w.relacoes["anoes"] = 10.0f;
    EXPECT_FALSE(w.destinar(f.petra, "faccao:anoes")) << "pede relação";
    w.relacoes["anoes"] = 40.0f;
    const int ouro = w.inventario.quantidade("ouro");
    ASSERT_TRUE(w.destinar(f.petra, "faccao:anoes"));
    EXPECT_NEAR(w.relacaoCom("anoes"), 40.0f + dados().linhagem.irmaos.relacao, 0.01f);
    EXPECT_LT(w.inventario.quantidade("ouro"), ouro);
    // A relação não esfria mais, e o casamento é para sempre
    const float r = w.relacaoCom("anoes");
    std::vector<std::string> notas;
    w.reputacao = {};
    for (int i = 0; i < 10; ++i) ++w.relogio.dia, w.noiteDasFaccoes(notas);
    EXPECT_GE(w.relacaoCom("anoes"), r);
    EXPECT_FALSE(w.podeDestinar(f.petra, "aldeia:pedra_alta").empty());
}

TEST(Irmaos, NaGuildaVoltaComOuroReliquiaOuFerimento) {
    Familia f = familia({"astuto"});
    World& w = f.w;
    EXPECT_FALSE(w.destinar(f.petra, "guilda")) << "sem guilda";
    // Direto no estado: a obra da guilda é testada em outro lugar
    Membro& m = *w.linhagem.membro(f.petra);
    m.destino = "guilda";
    m.proximo = w.relogio.dia + dados().linhagem.irmaos.viagem;
    int feridas = 0, ouros = 0;
    const size_t reliquias = w.reliquias.size();
    for (int i = 0; i < 400; ++i) {
        const bool antes = m.ferido;
        const auto notas = noite(w);
        feridas += !antes && m.ferido;
        ouros += tem(notas, "de ouro");
        ASSERT_GT(m.proximo, w.relogio.dia);
    }
    EXPECT_GT(feridas, 0);
    EXPECT_GT(ouros, 0);
    EXPECT_GT(w.reliquias.size(), reliquias);
    EXPECT_LE(w.reliquias.size(), dados().guilda.reliquias.size()) << "relíquia não se repete";
}

TEST(Irmaos, AMagoaCresceSemDestinoEPassaComUm) {
    Familia f = familia();
    World& w = f.w;
    const DadosIrmaos& d = dados().linhagem.irmaos;
    w.linhagem.membro(f.petra)->magoa = d.magoaDisputa - d.magoaNoite;
    EXPECT_FALSE(w.quemVaiContestar());
    EXPECT_TRUE(tem(noite(w), "Petra se sente esquecida"));
    ASSERT_TRUE(w.quemVaiContestar());
    EXPECT_FALSE(tem(noite(w), "se sente")) << "avisa uma vez só";
    ASSERT_TRUE(w.destinar(f.petra, "aldeia:pedra_alta"));
    noite(w), noite(w);
    EXPECT_FALSE(w.quemVaiContestar());
}

// A noite inteira do jogo passa pelos irmãos
TEST(Irmaos, DormirMoveOsDestinos) {
    Familia f = familia();
    World& w = f.w;
    ASSERT_TRUE(w.destinar(f.petra, "aldeia:pedra_alta"));
    const int proximo = w.irmao(f.petra)->proximo;
    for (int i = 0; i < 8; ++i) w.dormir(false);
    EXPECT_GT(w.irmao(f.petra)->proximo, proximo) << "o tributo da semana chegou";
    EXPECT_FLOAT_EQ(w.irmao(f.davan)->magoa, 8 * dados().linhagem.irmaos.magoaNoite);
}

TEST(Irmaos, NaSucessaoOsMaisNovosCrescemEOsPreteridosNaoEsquecem) {
    Familia f = familia();
    World& w = f.w;
    const int davia = por(w, "Mira", f.joren, {"sabio"}), pequeno = por(w, "Tomas", f.joren, {}, false);
    ASSERT_TRUE(w.destinar(f.petra, "aldeia:pedra_alta"));
    ASSERT_TRUE(w.passarCoroa(davia));  // a Selma, mais velha, foi pulada
    const DadosIrmaos& d = dados().linhagem.irmaos;
    EXPECT_EQ(w.irmaosDoReinado().size(), 2u);
    EXPECT_FLOAT_EQ(w.irmao(f.selma)->magoa, d.magoaInicial + d.magoaPreterido);
    ASSERT_TRUE(w.irmao(pequeno)) << "em quinze anos, a criança cresceu";
    EXPECT_EQ(w.irmao(pequeno)->tracos.size(), 2u);
    EXPECT_FLOAT_EQ(w.irmao(pequeno)->magoa, d.magoaInicial);
    EXPECT_FALSE(w.irmaoEm("aldeia:pedra_alta")) << "a tia deixou o posto";
    EXPECT_FALSE(w.pretendente()) << "ninguém passou do limite";
}

TEST(Irmaos, ADisputaTemTresSaidas) {
    auto contestada = [] {
        Familia f = familia();
        f.w.linhagem.membro(f.petra)->magoa = 70.0f;
        EXPECT_TRUE(f.w.passarCoroa(f.selma));
        EXPECT_TRUE(f.w.pretendente() && f.w.pretendente()->id == f.petra);
        EXPECT_EQ(f.w.opcoesDaDisputa().size(), 3u);
        return f;
    };
    const DadosIrmaos& d = dados().linhagem.irmaos;
    {  // terras
        Familia f = contestada();
        f.w.inventario.definir("ouro", 0);
        EXPECT_FALSE(f.w.resolverDisputa("terras")) << "sem ouro";
        f.w.inventario.definir("ouro", 500);
        ASSERT_TRUE(f.w.resolverDisputa("terras"));
        EXPECT_EQ(f.w.inventario.quantidade("ouro"), 500 - d.terras.at("ouro"));
        EXPECT_FALSE(f.w.pretendente());
        EXPECT_FALSE(f.w.resolverDisputa("terras")) << "já acabou";
    }
    {  // conselho: sem ninguém, não dá; leal, vence; desleal, perde
        Familia f = contestada();
        f.w.conselho.clear();
        EXPECT_FALSE(f.w.resolverDisputa("conselho"));
        f.w.conselho["marechal"] = "bram";
        f.w.lealdade["bram"] = 90;
        const float justica = f.w.reputacao.justica;
        ASSERT_TRUE(f.w.resolverDisputa("conselho"));
        EXPECT_GT(f.w.reputacao.justica, justica);
        Familia g = contestada();
        g.w.conselho = {{"marechal", "bram"}};
        g.w.lealdade["bram"] = 10;
        g.w.estado.felicidade = 50.0f;
        g.w.inventario.definir("ouro", 400);
        ASSERT_TRUE(g.w.resolverDisputa("conselho"));
        EXPECT_FLOAT_EQ(g.w.estado.felicidade, 50.0f - d.derrotaFelicidade);
        EXPECT_EQ(g.w.inventario.quantidade("ouro"), 320);
    }
    {  // exílio; e adiar custa felicidade
        Familia f = contestada();
        f.w.estado.felicidade = 60.0f;
        noite(f.w);
        EXPECT_FLOAT_EQ(f.w.estado.felicidade, 60.0f - d.adiarFelicidade);
        ASSERT_TRUE(f.w.resolverDisputa("exilio"));
        EXPECT_FLOAT_EQ(f.w.estado.felicidade, 60.0f - d.adiarFelicidade - d.exilioFelicidade);
        EXPECT_FALSE(f.w.pretendente());
    }
}

TEST(Irmaos, OSaveGuardaODestinoEOV19Abre) {
    const auto pasta = std::filesystem::temp_directory_path() / "koa_irmaos";
    std::filesystem::remove_all(pasta);
    Familia f = familia();
    ASSERT_TRUE(f.w.destinar(f.petra, "aldeia:pedra_alta"));
    f.w.linhagem.membro(f.davan)->magoa = 44.0f;
    f.w.linhagem.membro(f.davan)->ferido = true;
    f.w.linhagem.disputa = f.davan;
    SaveSystem s(pasta);
    ASSERT_TRUE(s.salvar(f.w.capturar()));
    auto d = s.carregar();
    ASSERT_TRUE(d);
    World w2;
    ASSERT_TRUE(w2.carregar(dados(), PASTA_DATA, nullptr));
    w2.aplicar(*d);
    EXPECT_EQ(w2.irmao(f.petra)->destino, "aldeia:pedra_alta");
    EXPECT_EQ(w2.irmao(f.petra)->proximo, f.w.irmao(f.petra)->proximo);
    EXPECT_FLOAT_EQ(w2.irmao(f.davan)->magoa, 44.0f);
    EXPECT_TRUE(w2.irmao(f.davan)->ferido);
    EXPECT_EQ(w2.linhagem.disputa, f.davan);
    // v19: os mesmos irmãos, sem destino nem mágoa
    auto fam = *ke::fs::lerTexto(pasta / "Save_001/family.json");
    for (const char* campo : {"\"destino\"", "\"magoa\"", "\"ferido\"", "\"disputa\""})
        for (size_t i = fam.find(campo); i != std::string::npos; i = fam.find(campo)) fam.replace(i, 2, "\"_");
    ke::fs::gravarTextoSeguro(pasta / "Save_001/family.json", fam);
    auto meta = *ke::fs::lerTexto(pasta / "Save_001/metadata.json");
    const std::string atual = "\"versao_formato\": " + std::to_string(VERSAO_SAVE);
    meta.replace(meta.find(atual), atual.size(), "\"versao_formato\": 19");
    ke::fs::gravarTextoSeguro(pasta / "Save_001/metadata.json", meta);
    d = s.carregar();
    ASSERT_TRUE(d);
    World w3;
    ASSERT_TRUE(w3.carregar(dados(), PASTA_DATA, nullptr));
    w3.aplicar(*d);
    EXPECT_EQ(w3.irmaosDoReinado().size(), 2u);
    EXPECT_TRUE(w3.irmao(f.petra)->destino.empty());
    EXPECT_FALSE(w3.pretendente());
    std::filesystem::remove_all(pasta);
}
