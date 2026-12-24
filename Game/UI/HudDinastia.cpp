// Parte do Hud: o fim da dinastia (1.38): o livro da família e a herança de quem volta
#include "Game/UI/Hud.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "Game/App/Contexto.h"
#include "Game/UI/Brasao.h"

namespace koa {

namespace {

const glm::vec4 LINHA_ESCOLHIDA{0.45f, 0.36f, 0.22f, 0.45f};

}

bool Hud::telaDoFinal(ke::Renderer2D& r, const World& w, float sombra) {
    const ke::Texture* t = rec_.textura("Assets/UI/telas/coroa_" + w.finalDaQueda() + ".png");
    if (t) r.quad(*t, {0, 0}, {640, 360}, {0, 0, 1, 1});
    r.retangulo({0, 0}, {640, 360}, {0.03f, 0.02f, 0.02f, t ? sombra : 1.0f});
    return t != nullptr;
}

void Hud::painelDinastia(ke::Renderer2D& r, const World& w, const std::vector<PaginaHistoria>& livro, int pagina, int sel, float tempo) {
    if (pagina < 0 || pagina >= static_cast<int>(livro.size())) return;
    const PaginaHistoria& pg = livro[pagina];
    const bool capa = pagina == 0, ultima = pagina + 1 == static_cast<int>(livro.size());
    telaDoFinal(r, w, capa ? 0.0f : 0.62f);
    if (capa) {
        // A ilustração do final inteira, com o nome da casa no pé
        cliques.area({0, 0}, {640, 360}, ID_PAGINA_DEPOIS);
        const float topo = 236.0f;
        for (int i = 0; i < 50; ++i) r.retangulo({0, topo - 50.0f + i}, {640, 1}, {0.03f, 0.02f, 0.02f, i / 50.0f * 0.84f});
        r.retangulo({0, topo}, {640, 360 - topo}, {0.03f, 0.02f, 0.02f, 0.84f});
        desenharEscudo(r, rec_, w.dadosCastelo(), w.brasao, {320 - TAMANHO_ESCUDO.x * 1.5f, topo - 66}, 3.0f);
        f_.desenharCentralizado(r, pg.titulo, {320, topo + 26}, cor::ouro, true, 4);
        float y = topo + 50;
        for (const std::string& l : pg.linhas)
            for (const auto& q : quebrarLinhas(f_, l, 520)) f_.desenharCentralizado(r, q, {320, y}, cor::texto), y += 12;
        rodapeTeclas(r, "E ou clique abrir o livro   Esc fechar", 346);
        return;
    }
    const glm::vec2 p{40, 22}, s{560, 316};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, pg.titulo, {320, p.y + 15}, cor::ouro, true, 2);
    if (!pg.periodo.empty()) f_.desenharCentralizado(r, pg.periodo, {320, p.y + 30}, cor::apagado);
    const std::string conta = std::format("{} de {}", pagina + 1, livro.size());
    f_.desenhar(r, conta, {p.x + s.x - 16 - f_.largura(conta), p.y + 11}, cor::apagado);
    // As setas de virar a página
    const float pulso = 0.8f + 0.2f * std::sin(tempo * 4.0f);
    auto seta = [&](const char* txt, float x, int id) {
        f_.desenhar(r, txt, {x, p.y + 10}, cor::ouro * glm::vec4(pulso, pulso, pulso, 1), true, 2);
        cliques.area({x - 8, p.y + 4}, {26, 24}, id);
    };
    seta("<", p.x + 18, ID_PAGINA_ANTES);
    if (!ultima) seta(">", p.x + 40, ID_PAGINA_DEPOIS);

    if (const Membro* rei = w.linhagem.membro(pg.rei)) {
        const glm::vec2 q{p.x + 18, p.y + 46};
        if (pg.chamado.empty()) cena(r, rei->reinou == 1 ? "queda" : "coroacao", q, {240, 116});
        else cenaDoChamado(r, pg.chamado, pg.alvo, q);
        retrato(r, retratoDe(w, *rei), {q.x + 2, q.y + 128}, 96);
        float y = q.y + 132;
        const float xt = q.x + 110;
        f_.desenhar(r, rei->nome, {xt, y}, cor::ouro);
        y += 13;
        for (const auto& l : quebrarLinhas(f_, textoTracos(dados_.linhagem, rei->tracos, w.mulher(*rei)), 130)) f_.desenhar(r, l, {xt, y}, cor::texto), y += 11;
        if (const Membro* c = w.linhagem.membro(rei->conjuge)) {
            y += 4;
            retrato(r, retratoDe(w, *c), {xt + 2, y + 2}, 44);
        }
        // À direita, o que o livro conta; o que não couber fica nas Crônicas
        const float xd = p.x + 278;
        y = p.y + 46;
        for (size_t i = 0; i < pg.linhas.size(); ++i) {
            const auto ls = quebrarLinhas(f_, pg.linhas[i], static_cast<int>(s.x) - 296);
            if (y + ls.size() * 11.0f > p.y + s.y - 24) break;
            for (const auto& l : ls) f_.desenhar(r, l, {xd, y}, i == 0 && !pg.chamado.empty() ? cor::bom : cor::texto), y += 11;
            y += 5;
        }
        rodapeTeclas(r, "A/D ou setas virar a página   Esc fechar", p.y + s.y - 10);
        return;
    }
    // O fecho: o que ficou, a última palavra e a escolha
    desenharEscudo(r, rec_, w.dadosCastelo(), w.brasao, {320 - TAMANHO_ESCUDO.x * 1.5f, p.y + 40}, 3.0f);
    float y = p.y + 130;
    for (const std::string& l : pg.linhas) {
        for (const auto& q : quebrarLinhas(f_, l, 460)) f_.desenharCentralizado(r, q, {320, y}, cor::texto), y += 12;
        y += 5;
    }
    const struct {
        const char *nome, *texto;
    } opcoes[] = {{"Seguir reinando", "O reino continua como está, sem o eco. O livro fica guardado na Família (Y)."},
                  {"Fundar uma nova dinastia", "Um reino novo, das cinzas, com o nome de um antepassado, uma relíquia e o brasão. Este fica salvo."}};
    y = p.y + 218;
    for (int k = 0; k < 2; ++k) {
        const glm::vec2 b{p.x + 40, y}, bt{s.x - 80, 31};
        r.retangulo(b, bt, k == sel ? LINHA_ESCOLHIDA : glm::vec4{0.047f, 0.031f, 0.024f, 0.42f});
        r.contorno(b, bt, k == sel ? cor::ouro * glm::vec4(pulso, pulso, pulso, 1) : cor::borda);
        cliques.area(b, bt, k);
        f_.desenhar(r, opcoes[k].nome, b + glm::vec2(10, 6), k == sel ? cor::ouro : cor::texto);
        f_.desenhar(r, opcoes[k].texto, b + glm::vec2(10, 18), cor::apagado);
        y += 36;
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique confirmar   A/D virar a página   Esc fechar", p.y + s.y - 10);
}

void Hud::painelHeranca(ke::Renderer2D& r, const World& w, int passo, int rei, int reliquia, int espaco, const std::vector<Espaco>& espacos, bool confirmar, float tempo) {
    cliques.limpar();
    telaDoFinal(r, w, 0.62f);
    const glm::vec2 p{60, 34}, s{520, 288};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    static const char* titulos[] = {"Que nome volta a Valdren?", "O que vem na bagagem?", "Onde guardar o novo reino?"};
    static const char* legendas[] = {"Quem funda a nova casa leva o nome e os traços de um antepassado.", "A herança vale desde o primeiro dia e não ocupa lugar na guilda.",
                                     "Cada espaço guarda uma partida."};
    passo = std::clamp(passo, 0, 2);
    f_.desenharCentralizado(r, titulos[passo], {320, p.y + 15}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, legendas[passo], {320, p.y + 31}, cor::apagado);
    const std::string conta = std::format("{} de 3", passo + 1);
    f_.desenhar(r, conta, {p.x + s.x - 16 - f_.largura(conta), p.y + 11}, cor::apagado);
    const float brilho = 0.4f + 0.05f * std::sin(tempo * 4.0f);
    const float xl = p.x + 16, larg = 236.0f, xd = p.x + 272;
    auto linha = [&](int k, int sel, float y, float h, float l) {
        if (k == sel) r.retangulo({xl, y - 3}, {l, h}, {0.45f, 0.36f, 0.22f, brilho});
        cliques.area({xl, y - 3}, {l, h}, k);
    };
    auto paragrafo = [&](const std::string& t, float& y, glm::vec4 c) {
        for (const auto& l : quebrarLinhas(f_, t, 230)) f_.desenhar(r, l, {xd, y}, c), y += 11;
        y += 4;
    };
    float y = p.y + 52;
    if (passo == 0) {
        const auto reis = w.reis();
        // Cabem doze nomes; com mais, a lista acompanha a escolha
        const int n = static_cast<int>(reis.size()), topo = std::clamp(rei - 11, 0, std::max(0, n - 12));
        for (int k = topo; k < std::min(n, topo + 12); ++k, y += 17) {
            linha(k, rei, y, 16, larg);
            f_.desenhar(r, reis[k]->nome, {xl + 8, y + 1}, k == rei ? cor::ouro : cor::texto);
            const std::string num = std::format("{}º reinado", reis[k]->reinou);
            f_.desenhar(r, num, {xl + larg - 8 - f_.largura(num), y + 1}, cor::apagado);
        }
        if (rei >= 0 && rei < n) {
            const Membro& m = *reis[rei];
            const bool ela = w.mulher(m);
            // Quem volta é jovem: o retrato de quem herda, não o de quem envelheceu
            retrato(r, ela ? "heroina" : "heroi", {xd + 2, p.y + 52}, 112);
            float yd = p.y + 174;
            paragrafo(m.nome, yd, cor::ouro);
            for (const std::string& t : m.tracos)
                if (const TracoLinhagem* x = dados_.linhagem.traco(t)) paragrafo(x->nomeDe(ela) + ". " + x->descricao, yd, cor::texto);
        }
    } else if (passo == 1) {
        const auto levar = w.reliquiasParaLevar();
        for (int k = 0; k < static_cast<int>(levar.size()); ++k, y += 17) {
            const ReliquiaDef* d = dados_.guilda.reliquia(levar[k]);
            linha(k, reliquia, y, 16, larg);
            f_.desenhar(r, d->nome, {xl + 8, y + 1}, k == reliquia ? cor::ouro : cor::texto);
        }
        float yd = p.y + 52;
        if (levar.empty()) {
            f_.desenhar(r, "Nenhuma relíquia guardada.", {xl + 8, y}, cor::apagado);
            paragrafo("A guilda não trouxe relíquias neste reino. Quem volta leva o nome e o brasão.", yd, cor::texto);
        } else if (reliquia >= 0 && reliquia < static_cast<int>(levar.size())) {
            const ReliquiaDef& d = *dados_.guilda.reliquia(levar[reliquia]);
            const EstadoReliquia* e = w.estadoReliquia(d.id);
            if (item(r, d.id, {xd, yd})) yd += 42;
            paragrafo(d.nome, yd, cor::ouro);
            paragrafo(d.texto, yd, cor::texto);
            paragrafo("Rende: " + textoEfeitos(d.efeitos) + ".", yd, cor::bom);
            // Levar uma maldição sem saber seria uma armadilha: aqui ela aparece sempre
            if (d.amaldicoada) paragrafo(e && e->purificada ? std::string("Purificada: a maldição se foi.") : "Amaldiçoada: " + textoEfeitos(d.maldicao) + ".", yd, e && e->purificada ? cor::bom : cor::ruim);
        }
    } else {
        for (int k = 0; k < static_cast<int>(espacos.size()); ++k, y += 36) {
            const Espaco& e = espacos[k];
            linha(k, espaco, y, 32, s.x - 32);
            f_.desenhar(r, std::format("Espaço {}", k + 1), {xl + 8, y + 2}, k == espaco ? cor::ouro : cor::texto);
            f_.desenhar(r, !e.texto.empty() ? e.texto : e.atual ? "Ainda não foi salva" : "Vazio", {xl + 84, y + 2}, e.texto.empty() && !e.atual ? cor::bom : cor::texto);
            if (e.atual) f_.desenhar(r, "Esta dinastia", {xl + 84, y + 14}, cor::ouro);
        }
        y += 10;
        const bool ocupado = espaco >= 0 && espaco < static_cast<int>(espacos.size()) && (!espacos[espaco].texto.empty() || espacos[espaco].atual);
        const std::string t = !ocupado ? "Esta dinastia fica salva no espaço dela, e a nova começa neste."
                              : espacos[espaco].atual ? "A nova dinastia toma o lugar desta. Uma cópia desta vai para a pasta Arquivo, dentro da pasta dos saves."
                                                      : "A nova dinastia toma o lugar da partida deste espaço. Uma cópia dela vai para a pasta Arquivo, dentro da pasta dos saves.";
        for (const auto& l : quebrarLinhas(f_, t, static_cast<int>(s.x) - 48)) f_.desenhar(r, l, {xl + 8, y}, ocupado ? cor::ruim : cor::texto), y += 12;
        if (confirmar) f_.desenharCentralizado(r, "E ou clique de novo para substituir.", {320, p.y + s.y - 34}, cor::ruim);
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique confirmar   Esc voltar", p.y + s.y - 10);
}

}
