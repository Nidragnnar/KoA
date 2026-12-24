// 1.31: as ilustrações das telas (Assets/UI): toda a que os dados pedem existe, no tamanho certo; a cena da manhã e a herdeira
#include <gtest/gtest.h>

#include <format>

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

World vilarejo() {
    World w;
    std::string erro;
    EXPECT_TRUE(w.carregar(dados(), PASTA_DATA, &erro)) << erro;
    for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 3000);
    return w;
}

// O tamanho vem do cabeçalho do PNG (bytes 16 a 23): a tela desenha sem escala, então tem de ser exato
void imagem(const std::string& nome, int largura, int altura) {
    const auto b = ke::fs::lerTexto(std::filesystem::path(PASTA_DATA).parent_path() / "Assets/UI" / (nome + ".png"));
    ASSERT_TRUE(b && b->size() > 24) << "falta " << nome;
    auto lado = [&](size_t i) {
        int v = 0;
        for (size_t k = i; k < i + 4; ++k) v = v * 256 + static_cast<unsigned char>((*b)[k]);
        return v;
    };
    EXPECT_EQ(lado(16), largura) << nome;
    EXPECT_EQ(lado(20), altura) << nome;
}

void cena(const std::string& n) { imagem("cenas/" + n, 480, 270); }
void mini(const std::string& n) { imagem("cenas/mini/" + n, 128, 72); }
void rosto(const std::string& n) { imagem("retratos/" + n, 136, 136); }
void rostinho(const std::string& n) { imagem("retratos/mini/" + n, 72, 72); }

}

TEST(Cenas, TudoQueOsDadosPedemTemImagem) {
    const GameData& d = dados();
    for (int e = 0; e < 4; ++e) imagem(std::format("telas/era_{}", e), 1280, 720), cena(std::format("era_{}", e));
    for (const auto& [id, f] : d.coroa.finais) imagem("telas/coroa_" + id, 1280, 720);
    for (const auto& x : d.conselho.decisoes) cena("decisao_" + x.id);
    for (const auto& [id, x] : d.escolhas) cena("escolha_" + id);
    for (const auto& x : d.lore.pistas) cena("pista_" + x.id);
    for (const auto& x : d.estacoes.eventos) cena("evento_" + x.id);
    for (const auto& x : d.estacoes.estacoes) cena("estacao_" + x.id);
    for (const auto& x : d.guilda.destinos)
        if (x.id != "pantano" && x.id != "torre_selo") cena("destino_" + x.id);
    for (const char* n : {"regiao_pantano", "regiao_torre", "destino_oculto", "casamento", "nascimento", "coroacao", "manha", "batalha", "desmaio", "festival",
                          "conselho", "guilda", "forja", "cozinha", "mercado", "cronicas", "ala_quartel"})
        cena(n);
    imagem("cenas/mapa_terras", 688, 388);  // 1.34
    for (const char* n : {"floresta", "cripta", "minas", "pantano", "torre"}) mini(std::string("regiao_") + n);
    for (const auto& x : d.mundo.aldeias) mini("aldeia_" + x.id), rostinho(x.id);
    for (const auto& x : d.castelo.alas) mini("ala_" + x.id);
    for (const auto& x : d.mundo.viajantes) rostinho(x.id);
    for (const auto& x : d.guilda.aventureiros) rosto(x.id);
    for (const auto& x : d.faccoes.faccoes) rosto("lider_" + x.id), rostinho("lider_" + x.id), rosto("emissario_" + x.id);
    for (const auto& x : d.guarda.tipos) rostinho(x.id);
    for (const auto& x : d.linhagem.conjuges) rosto(x.npc.empty() ? "conjuge_" + x.faccao : x.npc);
    for (const char* n : {"heroi", "heroina", "principe", "principe_azul", "principe_vinho", "heroina_azul", "heroina_vinho", "menino", "menina", "rei_velho", "rainha_velha"}) rosto(n);
    for (const auto& [id, i] : d.inimigos)
        if (i.chefe && !d.chamados.brasaDoInimigo(id)) rostinho(id);  // 1.36: a brasa em bicho comum fica sem rosto na barra
    for (const auto& [id, n] : d.npcs)
        if (!n.visitante()) rostinho(id);  // quem pode ter cargo no conselho
    for (const auto& x : d.guilda.reliquias) imagem("itens/" + x.id, 64, 64);
    for (const auto& [id, x] : d.equipamentos) imagem("itens/" + id, 44, 44);
}

TEST(Cenas, AManhaMostraOQueANoiteTrouxe) {
    World w = vilarejo();
    w.dormir(false);
    EXPECT_EQ(w.ultimoRelatorio.cena, "") << "primavera, um dia comum: a manhã de sempre";
    w.dormir(true);
    EXPECT_EQ(w.ultimoRelatorio.cena, "desmaio");
    while (!w.festivalHoje()) ++w.relogio.dia;
    w.dormir(false);
    EXPECT_EQ(w.ultimoRelatorio.cena, "festival");
    // Casamento, filho e coroa passada
    for (auto [e, m, rel] : w.reg.view<const Morador, Relacionamento>().each())
        if (m.id == "edda") rel.afinidade = 800;
    ASSERT_TRUE(w.casar("edda"));
    while (w.linhagem.filhosDe(w.herdeiro().id).empty()) {
        ASSERT_LT(w.relogio.dia, 60);
        w.dormir(false);
    }
    EXPECT_EQ(w.ultimoRelatorio.cena, "nascimento");
    const int id = w.linhagem.filhosDe(w.herdeiro().id)[0]->id;
    for (int i = 0; i < 28; ++i) w.dormir(false);
    ASSERT_TRUE(w.passarCoroa(id));
    EXPECT_EQ(w.ultimoRelatorio.cena, "coroacao");
}

// A figura de quem reina segue o nome, como a do povo
TEST(Cenas, AHerdeiraTemFiguraPropria) {
    World w = vilarejo();
    EXPECT_FALSE(w.herdeira()) << "o fundador é o Aren";
    w.linhagem.membro(w.linhagem.atual)->nome = *dados().povo.femininos.begin();
    EXPECT_TRUE(w.herdeira());
    const auto atlas = ke::fs::lerTexto(std::filesystem::path(PASTA_DATA).parent_path() / "Assets/Sprites/atlas.json");
    ASSERT_TRUE(atlas);
    for (const char* dir : {"baixo", "cima", "lado"}) {
        for (int q = 0; q < 4; ++q) EXPECT_NE(atlas->find(std::format("\"heroina_{}_{}\"", dir, q)), std::string::npos);
        for (int q = 0; q < 2; ++q)
            for (const char* g : {"golpe", "espada"}) EXPECT_NE(atlas->find(std::format("\"heroina_{}_{}_{}\"", dir, g, q)), std::string::npos);
    }
}
