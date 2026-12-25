// 1.31.1: os textos concordam com quem é: a herdeira, as mulheres do povo, da família e da guilda
#include <gtest/gtest.h>

#include <filesystem>
#include <functional>

#include <nlohmann/json.hpp>

#include "Engine/Platform/FileSystem.h"
#include "Game/Data/Genero.h"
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

World vilarejo(const std::string& quemReina) {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    w.linhagem.membro(w.linhagem.atual)->nome = quemReina;
    return w;
}

// Sobrou marca de forma, ou "herdeiro" para ela? (Varek, o Herdeiro Esquecido, não aparece nestes textos)
void limpo(const std::string& texto, const std::string& onde, bool mulher) {
    EXPECT_EQ(texto.find('|'), std::string::npos) << onde << ": " << texto;
    if (mulher) {
        EXPECT_EQ(texto.find("erdeiro"), std::string::npos) << onde << ": " << texto;
    }
}

}

TEST(Feminino, AMarcaEscolheAForma) {
    EXPECT_EQ(concordar("{O herdeiro|A herdeira} chegou.", false), "O herdeiro chegou.");
    EXPECT_EQ(concordar("{O herdeiro|A herdeira} chegou.", true), "A herdeira chegou.");
    EXPECT_EQ(concordar("{nome} viu {o rei|a rainha} e {ele|ela} riu", true), "{nome} viu a rainha e ela riu") << "{nome}, sem barra, fica para depois";
    EXPECT_EQ(concordar("Oswin {o|a} trouxe", true), "Oswin a trouxe");
    EXPECT_EQ(concordar("sem marca", true), "sem marca");
    EXPECT_EQ(concordar("aberta { e | solta", true), "aberta { e | solta") << "marca sem fim não estraga o texto";
}

TEST(Feminino, PovoTemOficioEJeitoNaFormaCerta) {
    const DadosPovo& p = dados().povo;
    EXPECT_EQ(p.profissao("lavrador")->nomeDe(true), "lavradora");
    EXPECT_EQ(p.profissao("lavrador")->nomeDe(false), "lavrador");
    EXPECT_EQ(p.profissao("curandeira")->nomeDe(true), "curandeira");
    EXPECT_EQ(p.profissao("curandeira")->nomeDe(false), "curandeiro") << "o id fica (saves antigos), o nome concorda";
    EXPECT_EQ(p.traco("festeiro")->nomeDe(true), "festeira");
    EXPECT_EQ(p.traco("paciente")->nomeDe(true), "paciente");
    // Quem termina em "o" ou "or" no masculino precisa da outra forma
    auto confere = [](const std::string& nome, const std::string& f) {
        if (nome.ends_with("o") || nome.ends_with("or")) EXPECT_TRUE(!f.empty() && f != nome) << nome;
    };
    for (const auto& x : p.profissoes) confere(x.nome, x.nomeF);
    for (const auto& x : p.tracos) confere(x.nome, x.nomeF);
    for (const auto& x : dados().linhagem.tracos) confere(x.nome, x.nomeF);
}

TEST(Feminino, TitulosDaHerdeira) {
    World ele = vilarejo("Aren"), ela = vilarejo("Petra");
    EXPECT_FALSE(ele.herdeira());
    EXPECT_TRUE(ela.herdeira());
    EXPECT_EQ(ele.nomeTitulo(), "Herdeiro Exilado");
    EXPECT_EQ(ela.nomeTitulo(), "Herdeira Exilada");
    for (const TituloDef& t : dados().lore.titulos) {
        EXPECT_FALSE(t.nomeF.empty()) << t.id;
        limpo(t.nomeDe(true) + ela.concorda(t.descricao), t.id, true);
        limpo(t.nomeDe(false) + ele.concorda(t.descricao), t.id, false);
    }
    // O título muda de forma com a coroa: o conquistado pelo pai vale para a filha
    ele.tirarEventos();
    ele.marcar("casa_reconstruida");
    EXPECT_EQ(ele.nomeTitulo(), "Senhor das Cinzas");
    ele.linhagem.membro(ele.linhagem.atual)->nome = "Petra";
    EXPECT_EQ(ele.nomeTitulo(), "Senhora das Cinzas");
}

TEST(Feminino, CronicasFalasEEscolhasConcordam) {
    World ele = vilarejo("Aren"), ela = vilarejo("Petra");
    ela.cronicas.clear();
    ela.marcar("primeira_colheita");
    ASSERT_FALSE(ela.cronicas.empty());
    EXPECT_TRUE(ela.cronicas.front().texto.starts_with("A herdeira colheu")) << ela.cronicas.front().texto;
    for (const auto& [marco, texto] : dados().lore.paginas) limpo(ela.concorda(texto), marco, true), limpo(ele.concorda(texto), marco, false);
    for (const auto& [id, n] : dados().npcs)
        for (const EntradaFala& f : n.dialogos)
            for (const std::string& x : f.falas) limpo(ela.concorda(x), id, true), limpo(ele.concorda(x), id, false);
    for (const auto& [id, e] : dados().escolhas)
        for (const std::string& x : e.texto) limpo(ela.concorda(x), id, true), limpo(ele.concorda(x), id, false);
    const Conversa c = ela.conversar("maelis");
    ASSERT_FALSE(c.falas.empty());
    EXPECT_NE(c.falas.front().find("herdeira"), std::string::npos) << c.falas.front();
}

// A marca só pode estar onde o jogo a resolve; em outro arquivo ela apareceria crua na tela
TEST(Feminino, AMarcaSoExisteOndeOJogoResolve) {
    const std::set<std::string> resolvidos{"cronicas.json", "titulos.json", "dialogos.json", "escolhas.json", "dinastia.json", "diplomacia.json"};
    for (const auto& a : std::filesystem::recursive_directory_iterator(PASTA_DATA)) {
        if (a.path().extension() != ".json") continue;
        const auto texto = ke::fs::lerTexto(a.path());
        ASSERT_TRUE(texto) << a.path();
        const auto nome = a.path().filename().string();
        std::function<void(const nlohmann::json&, const std::string&)> ver = [&](const nlohmann::json& j, const std::string& chave) {
            if (chave.starts_with("_")) return;
            if (j.is_string()) {
                const auto s = j.get<std::string>();
                const bool marca = concordar(s, false) != s;
                // nos títulos e nas escolhas, só a descrição e o texto passam pela forma
                const bool terra = nome.starts_with("terra_") && chave != "nome";  // 1.40: falas, histórias e bênçãos (Visitas.TodaFalaConcorda)
                const bool pode = terra || resolvidos.contains(nome) && (nome != "titulos.json" || chave == "descricao") && (nome != "escolhas.json" || chave == "texto") && (nome != "dinastia.json" || chave == "volta") &&
                                  (nome != "diplomacia.json" || chave == "resposta" || dados().faccoes.faccao(chave) || chave == "texto");
                EXPECT_TRUE(!marca || pode) << nome << " [" << chave << "]: " << s;
            } else if (j.is_object()) {
                for (const auto& [k, v] : j.items()) ver(v, k);
            } else if (j.is_array()) {
                for (const auto& v : j) ver(v, chave);
            }
        };
        ver(nlohmann::json::parse(*texto), "");
    }
}

TEST(Feminino, FamiliaEGuildaConcordam) {
    World w = vilarejo("Aren");
    auto membro = [](const char* nome, const char* npc, const char* faccao) {
        Membro m;
        m.nome = nome, m.npc = npc, m.faccao = faccao;
        return m;
    };
    EXPECT_TRUE(w.mulher(membro("Edda", "edda", "")));
    EXPECT_TRUE(w.mulher(membro("Irmã Maelis", "maelis", "")));
    EXPECT_TRUE(w.mulher(membro("Tilda", "tilda", "")));
    EXPECT_FALSE(w.mulher(membro("Bram", "bram", "")));
    EXPECT_FALSE(w.mulher(membro("Oswin", "oswin", "")));
    EXPECT_TRUE(w.mulher(membro("Hilda Barba-de-Ferro", "", "anoes")));
    EXPECT_FALSE(w.mulher(membro("Arin Vauren", "", "ordem")));
    EXPECT_TRUE(w.mulher(membro("Sera, a Cinzenta", "", "culto")));
    EXPECT_TRUE(w.mulher(membro("Petra", "", "")));
    EXPECT_EQ(textoTracos(dados().linhagem, {"carismatico", "forte"}, true), "Carismática, Forte");
    EXPECT_EQ(textoTracos(dados().linhagem, {"carismatico", "forte"}), "Carismático, Forte");
    EXPECT_STREQ(palavraLealdade(60, true), "Satisfeita");
    EXPECT_STREQ(palavraLealdade(60), "Satisfeito");
    w.aventureiros["ysolde"] = {}, w.aventureiros["kael"] = {};
    EXPECT_EQ(w.situacaoAventureiro("ysolde"), "pronta");
    EXPECT_EQ(w.situacaoAventureiro("kael"), "pronto");
    w.aventureiros["ysolde"].feridoAte = w.relogio.dia + 2;
    EXPECT_EQ(w.situacaoAventureiro("ysolde"), "ferida (2 dias)");
}
