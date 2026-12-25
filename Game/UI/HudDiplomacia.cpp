// Parte do Hud: a diplomacia (1.39): os vizinhos, um povo de cada vez, e a audiência com o emissário
#include <algorithm>
#include <cmath>
#include <format>

#include "Game/UI/Hud.h"
#include "Game/App/Contexto.h"
#include "Game/Exploration/Components.h"

namespace koa {

std::vector<std::string> Hud::acoesVizinhos(const std::string& povo) const {
    std::vector<std::string> v{"p:presente"};
    for (const TratadoDef& t : dados_.faccoes.tratados)
        if (t.faccao == povo) v.push_back("t:" + t.id);
    for (const MissaoDef& m : dados_.missoes)
        if (m.faccao == povo) v.push_back("m:" + m.id);
    return v;
}

void Hud::painelVizinhos(ke::Renderer2D& r, const World& w, const std::string& povo, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{36, 14}, s{568, 332};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Os Vizinhos de Valdren", {320, p.y + 11}, cor::ouro, true, 2);
    const DadosFaccoes& df = dados_.faccoes;
    // A reputação: três barras de -100 a 100, com o nome de cada ponta (centralizadas)
    static const std::tuple<const char*, const char*, const char*> eixos[] = {
        {"justica", "Tirano", "Justo"}, {"generosidade", "Avarento", "Generoso"}, {"devocao", "Arcano", "Devoto"}};
    constexpr float LB = 44.0f, GAP = 18.0f;
    float total = -GAP;
    for (const auto& [eixo, neg, pos] : eixos) total += f_.largura(neg) + 5 + LB + 5 + f_.largura(pos) + GAP;
    float x = 320 - total / 2;
    for (const auto& [eixo, neg, pos] : eixos) {
        const float v = w.reputacao.eixo(eixo);
        f_.desenhar(r, neg, {x, p.y + 26}, v <= -df.limiteFama ? cor::ruim : cor::apagado);
        const float bx = x + f_.largura(neg) + 5;
        r.retangulo({bx, p.y + 28}, {LB, 4}, {0.12f, 0.1f, 0.09f, 1});
        r.retangulo({bx + LB / 2, p.y + 26}, {1, 8}, cor::borda);
        r.retangulo({std::floor(bx + LB / 2 + v / 100.0f * LB / 2) - 1, p.y + 25}, {3, 10}, cor::ouro);
        f_.desenhar(r, pos, {bx + LB + 5, p.y + 26}, v >= df.limiteFama ? cor::bom : cor::apagado);
        x = bx + LB + 5 + f_.largura(pos) + GAP;
    }
    r.retangulo({p.x + 12, p.y + 40}, {s.x - 24, 1}, cor::borda);
    auto corRelacao = [&](float rel) { return rel >= 10 ? cor::bom : rel <= -10 ? cor::ruim : cor::texto; };
    const glm::vec4 fundo{0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)};

    // À esquerda: os povos que Valdren conhece
    const auto povos = w.povosConhecidos();
    constexpr float LE = 156.0f;
    float y = p.y + 47;
    for (size_t k = 0; k < povos.size(); ++k) {
        const FaccaoDef& f = *povos[k];
        const float rel = w.relacaoCom(f.id);
        const bool s1 = f.id == povo;
        if (s1) r.retangulo({p.x + 12, y - 2}, {LE, 46}, fundo), r.retangulo({p.x + 12, y - 2}, {2, 46}, cor::ouro);
        cliques.area({p.x + 12, y - 2}, {LE, 46}, ID_LUGAR + static_cast<int>(k));
        retrato(r, "mini/lider_" + f.id, {p.x + 18, y + 2}, 36);
        const float xt = p.x + 60;
        f_.desenhar(r, caber(f_, f.lar, 106), {xt, y + 2}, s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, w.rivalNoConflito(f.id).empty() ? w.faixaCom(f.id) : "em guerra", {xt, y + 14}, w.rivalNoConflito(f.id).empty() ? corRelacao(rel) : cor::ruim);
        barra(r, {xt, y + 28}, 74, (rel + 100.0f) / 200.0f, corRelacao(rel));
        f_.desenhar(r, std::format("{:+.0f}", rel), {xt + 80, y + 26}, cor::apagado);
        y += 48;
    }
    r.retangulo({p.x + LE + 18, p.y + 47}, {1, s.y - 70}, cor::borda);

    // À direita: quem são, o que se pode fazer e os detalhes da linha escolhida
    const FaccaoDef* f = df.faccao(povo);
    if (!f) return;
    x = p.x + LE + 28;
    const float larg = p.x + s.x - 16 - x;
    y = p.y + 47;
    retrato(r, "lider_" + f->id, {x + 1, y + 1}, 68);
    const float xt = x + 78;
    const int lt = static_cast<int>(larg) - 78;
    f_.desenhar(r, f->nome, {xt, y}, cor::ouro);
    std::string lider = f->lider + ", " + f->onde;
    if (lider[0] >= 'a' && lider[0] <= 'z') lider[0] = static_cast<char>(lider[0] - 'a' + 'A');
    f_.desenhar(r, caber(f_, lider, lt), {xt, y + 12}, cor::apagado);
    float yd = y + 25;
    for (const auto& l : quebrarLinhas(f_, f->descricao, lt)) f_.desenhar(r, l, {xt, yd}, cor::texto), yd += 11;
    if (const std::string rival = w.rivalNoConflito(povo); !rival.empty())
        f_.desenhar(r, caber(f_, std::format("{}: contra {} (R: Terras)", w.conflitoAtual()->nome, df.faccao(rival)->comArtigo()), lt), {xt, yd}, cor::ruim);
    y += 76;
    const auto acoes = acoesVizinhos(povo);
    for (int k = 0; k < static_cast<int>(acoes.size()); ++k) {
        const std::string id = acoes[k].substr(2);
        std::string nome, detalhe, estado;
        glm::vec4 corEstado = cor::apagado;
        if (acoes[k].starts_with("p:")) {
            nome = "Mandar um presente";
            detalhe = std::format("+{:.0f} de relação, uma vez a cada {} dias", dados_.diplomacia.ganhoPresente, dados_.diplomacia.intervaloPresente);
            const std::string falta = w.podeAgirNoPovo("presente", povo);
            estado = falta.empty() ? "E manda" : falta.starts_with("Faltam") ? "sem recursos" : "já mandou";
            corEstado = falta.empty() ? cor::ouro : falta.starts_with("Faltam") ? cor::ruim : cor::apagado;
        } else if (acoes[k].starts_with("t:")) {
            const TratadoDef* t = df.tratado(id);
            nome = "Tratado: " + t->nome;
            detalhe = textoTratado(t->efeitos);
            if (w.tratados.contains(id)) estado = "em vigor", corEstado = cor::bom;
            else if (w.relacaoCom(povo) < t->requer) estado = std::format("pede {:+d}", t->requer);
            else if (!w.inventario.tem(t->custo)) estado = "sem recursos", corEstado = cor::ruim;
            else estado = "E assina", corEstado = cor::ouro;
        } else {
            const auto it = std::ranges::find(dados_.missoes, id, &MissaoDef::id);
            nome = "Missão: " + it->nome;
            detalhe = it->descricao;
            const auto em = w.missoes.find(id);
            if (em == w.missoes.end()) estado = "E aceita", corEstado = cor::ouro;
            else if (em->second.concluida) estado = "cumprida", corEstado = cor::bom;
            else estado = std::format("{}/{}", std::min(w.progressoMissao(*it), it->objetivo.quantidade), it->objetivo.quantidade);
        }
        const bool s1 = k == sel;
        if (s1) r.retangulo({x - 4, y - 3}, {larg + 8, 25}, fundo);
        cliques.area({x - 4, y - 3}, {larg + 8, 25}, k);
        f_.desenhar(r, estado, {x + larg - f_.largura(estado), y}, corEstado);
        f_.desenhar(r, caber(f_, nome, static_cast<int>(larg) - 12 - f_.largura(estado)), {x, y}, s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, caber(f_, detalhe, static_cast<int>(larg) - 8), {x + 8, y + 11}, cor::apagado);
        y += 26;
    }
    // Embaixo: o que a linha escolhida diz por inteiro, o custo e o que falta
    r.retangulo({x, y}, {larg, 1}, cor::borda);
    y += 6;
    if (sel >= 0 && sel < static_cast<int>(acoes.size())) {
        const std::string id = acoes[sel].substr(2);
        auto paragrafo = [&](const std::string& t, glm::vec4 c) {
            for (const auto& l : quebrarLinhas(f_, t, static_cast<int>(larg))) f_.desenhar(r, l, {x, y}, c), y += 11;
        };
        auto preco = [&](const Custo& c, const std::string& estado, bool pode) {
            float cx = x;
            if (!c.empty()) {
                f_.desenhar(r, "Custa:", {x, y + 1}, cor::apagado);
                custoEmLinha(r, c, w.inventario, {x + f_.largura("Custa:") + 6, y + 1});
                cx = x + 150;
            }
            f_.desenhar(r, caber(f_, estado, static_cast<int>(x + larg - cx)), {cx, y + 1}, pode ? cor::bom : cor::apagado);
        };
        if (acoes[sel].starts_with("p:")) {
            paragrafo("Uma carroça com ouro e comida, sem pedir nada em troca. Eles notam.", cor::texto);
            const std::string falta = w.podeAgirNoPovo("presente", povo);
            preco(dados_.diplomacia.presente, falta.empty() ? "Pronta para partir (E)." : falta, falta.empty());
        } else if (acoes[sel].starts_with("t:")) {
            const TratadoDef* t = df.tratado(id);
            paragrafo(t->descricao, cor::texto);
            const std::string falta = w.podeAssinar(id);
            const bool vigor = w.tratados.contains(id);
            preco(vigor ? Custo{} : t->custo, vigor ? "Em vigor. Romper custa 15 de relação (E)." : falta.empty() ? "Pronto para assinar (E)." : falta, falta.empty());
        } else {
            const auto it = std::ranges::find(dados_.missoes, id, &MissaoDef::id);
            paragrafo(it->descricao, cor::texto);
            std::string premio;
            for (const auto& [rid, q] : it->recompensa) premio += std::format("{}{} de {}", premio.empty() ? "" : ", ", q, minusculo(dados_.nomeRecurso(rid)));
            paragrafo(std::format("Recompensa: {}{}+{} de relação", premio, premio.empty() ? "" : " e ", it->relacao), cor::bom);
        }
    }
    rodapeTeclas(r, "A/D ou clique povo   W/S escolher   E confirmar   T ou Esc fechar", p.y + s.y - 10);
}

// Um balão por cima de quem fala, sem sair da tela
void Hud::baloes(ke::Renderer2D& r, const World& w, glm::vec2 canto, glm::vec2 vista) {
    for (auto [e, p, v] : w.reg.view<const Posicao, const Vizinho>().each()) {
        if (v.falando <= 0.0f || v.fala.empty()) continue;
        const auto ls = quebrarLinhas(f_, v.fala, 150);
        float larg = 0.0f;
        for (const auto& l : ls) larg = std::max(larg, static_cast<float>(f_.largura(l)));
        const glm::vec2 s{larg + 12, ls.size() * 11.0f + 7};
        const glm::vec2 o = glm::floor(glm::clamp(p.v - glm::vec2(s.x / 2, 34 + s.y), canto + 4.0f, canto + vista - s - 4.0f));
        r.retangulo(o, s, {0.09f, 0.07f, 0.06f, 0.92f});
        r.contorno(o, s, cor::borda);
        const glm::vec2 bico{std::clamp(std::floor(p.v.x), o.x + 6, o.x + s.x - 8), o.y + s.y};
        for (int i = 0; i < 4; ++i) r.retangulo(bico + glm::vec2(i - 3, i), {7.0f - 2 * i, 1}, {0.09f, 0.07f, 0.06f, 0.92f});
        for (size_t i = 0; i < ls.size(); ++i) f_.desenhar(r, ls[i], o + glm::vec2(6, 4 + i * 11.0f), cor::texto);
    }
}

// O emissário na praça (ou, na terra dele, quem lidera): o rosto à esquerda, o que ele diz e as respostas à direita. Depois de escolher, a resposta dele
void Hud::painelAudiencia(ke::Renderer2D& r, const World& w, const Audiencia& a, const std::string& resposta, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0.03f, 0.02f, 0.02f, 0.5f});
    const bool fim = !resposta.empty() || a.respondida;
    constexpr int LARG = 372;
    const auto fala = quebrarLinhas(f_, "\"" + (!resposta.empty() ? resposta : a.respondida ? "Já tenho a minha resposta. Descanso um pouco e pego a estrada." : a.texto) + "\"", LARG);
    float alt = 48.0f + fala.size() * 12.0f + 10.0f;
    if (!fim) alt += a.opcoes.size() * 34.0f;
    alt = std::max(alt + 22.0f, 214.0f);
    const glm::vec2 p{34, std::floor(180 - alt / 2)}, s{572, alt};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    retrato(r, a.retrato, {p.x + 16, p.y + 18}, 136);
    const FaccaoDef* f = dados_.faccoes.faccao(a.povo);
    const float rel = w.relacaoCom(a.povo);
    const glm::vec4 cr = rel >= 10 ? cor::bom : rel <= -10 ? cor::ruim : cor::texto;
    f_.desenharCentralizado(r, w.faixaCom(a.povo), {p.x + 84, p.y + 164}, cr);
    barra(r, {p.x + 34, p.y + 176}, 100, (rel + 100.0f) / 200.0f, cr);
    const float x = p.x + 176;
    float y = p.y + 16;
    f_.desenhar(r, a.nome, {x, y}, cor::ouro);
    if (f) f_.desenhar(r, (a.lider ? f->nome : "Veio de longe: " + f->lar), {x, y + 12}, cor::apagado);
    y += 32;
    for (const auto& l : fala) f_.desenhar(r, l, {x, y}, cor::texto), y += 12;
    y += 10;
    if (!fim)
        for (size_t i = 0; i < a.opcoes.size(); ++i) {
            const OpcaoAudiencia& o = a.opcoes[i];
            const bool s1 = static_cast<int>(i) == sel, pode = o.falta.empty();
            if (s1) r.retangulo({x - 6, y - 4}, {LARG + 12.0f, 32}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
            cliques.area({x - 6, y - 4}, {LARG + 12.0f, 32}, static_cast<int>(i));
            f_.desenhar(r, o.nome, {x, y}, !pode ? cor::apagado : s1 ? cor::ouro : cor::texto);
            float cx = x + 8;
            if (!o.custo.empty()) {
                custoEmLinha(r, o.custo, w.inventario, {cx, y + 13});
                cx += 34.0f * o.custo.size() + 10.0f;
            }
            f_.desenhar(r, caber(f_, pode ? o.efeito : o.falta, static_cast<int>(x + LARG - cx)), {cx, y + 13}, pode ? cor::apagado : cor::ruim);
            y += 34;
        }
    rodapeTeclas(r, fim ? (a.lider ? "E ou clique continuar" : "E ou clique fechar") : "W/S ou mouse escolher   E ou clique responder   Esc " + std::string(a.lider ? "sair" : "depois"), p.y + s.y - 11);
}

}
