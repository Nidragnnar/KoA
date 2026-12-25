#include "Game/Render/WorldRenderer.h"

#include "Game/Render/Animacao.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <functional>

#include "Game/Exploration/Components.h"
#include "Game/Combat/Combate.h"
#include "Game/NPC/Npc.h"
#include "Game/UI/Brasao.h"

namespace koa {

WorldRenderer::WorldRenderer(ke::ResourceManager& rec) : rec_(rec) {
    for (int t = 0; t < T_QTD; ++t)
        for (int v = 0; v < VARIANTES_CHAO; ++v)
            for (int e = 0; e < 4; ++e) tiles_[t][v][e] = &comEra(std::format("terreno_{}_{}", t, v), e);
    // 1.21: recortes das bordas de cada era (a era sem recorte usa o da anterior)
    for (int e = 0; e < 4; ++e)
        for (int t = 0; t < T_QTD; ++t)
            for (int m = 0; m < 16; ++m) {
                const std::string n = e == 0 ? std::format("terreno_{}_0_b{}", t, m) : std::format("terreno_{}_0_e{}_b{}", t, e, m);
                bordas_[e][t][m] = rec_.temRegiao(n) ? &rec_.regiao(n) : e > 0 ? bordas_[e - 1][t][m] : nullptr;
            }
}

const WorldRenderer::Bordas& WorldRenderer::bordasDoEstilo(const std::string& estilo) {
    auto it = bordasEstilo_.find(estilo);
    if (it == bordasEstilo_.end()) {
        Bordas b{};
        for (int t = 0; t < T_QTD; ++t)
            for (int m = 0; m < 16; ++m)
                if (const std::string n = std::format("{}_terreno_{}_0_b{}", estilo, t, m); rec_.temRegiao(n)) b[t][m] = &rec_.regiao(n);
        it = bordasEstilo_.emplace(estilo, b).first;
    }
    return it->second;
}

const ke::SpriteRegion& WorldRenderer::comEra(const std::string& nome, int era) {
    // "nome_eN" quando existe; senão, o da era anterior mais próxima (cache por nome)
    auto it = cacheEra_.find(nome);
    if (it == cacheEra_.end()) {
        std::array<const ke::SpriteRegion*, 4> v{};
        v[0] = &rec_.regiao(nome);
        for (int e = 1; e < 4; ++e) {
            const std::string n = std::format("{}_e{}", nome, e);
            v[e] = rec_.temRegiao(n) ? &rec_.regiao(n) : v[e - 1];
        }
        it = cacheEra_.emplace(nome, v).first;
    }
    return *it->second[std::clamp(era, 0, 3)];
}

const ke::SpriteRegion& WorldRenderer::comEstilo(const std::string& estilo, const std::string& nome, int era) {
    if (estilo.empty()) return comEra(nome, era);
    const std::string chave = estilo + "|" + nome;
    auto it = cacheEstilo_.find(chave);
    if (it == cacheEstilo_.end()) {
        const std::string proprio = estilo + "_" + nome;
        it = cacheEstilo_.emplace(chave, rec_.temRegiao(proprio) ? &rec_.regiao(proprio) : nullptr).first;
    }
    return it->second ? *it->second : comEra(nome, era);
}

const WorldRenderer::TabelaTiles& WorldRenderer::tilesDoEstilo(const std::string& estilo) {
    auto it = tilesEstilo_.find(estilo);
    if (it == tilesEstilo_.end()) {
        TabelaTiles t{};
        for (int ter = 0; ter < T_QTD; ++ter)
            for (int v = 0; v < VARIANTES_CHAO; ++v)
                if (const std::string n = std::format("{}_terreno_{}_{}", estilo, ter, v); rec_.temRegiao(n)) t[ter][v] = &rec_.regiao(n);
        it = tilesEstilo_.emplace(estilo, t).first;
    }
    return it->second;
}

// 1.24: pontos de névoa onde a floresta encontra o campo (blocos de 4×4 tiles com algumas árvores, mas não cheios delas);
// refeito só quando muda a região
const std::vector<glm::vec2>& WorldRenderer::nevoaDaBorda(const World& w) {
    if (nevoaChave_ == w.regiaoAtual) return nevoaBorda_;
    nevoaChave_ = w.regiaoAtual;
    nevoaBorda_.clear();
    const int bx = w.mapa.largura() / 4 + 1, by = w.mapa.altura() / 4 + 1;
    std::vector<int> arvores(static_cast<size_t>(bx * by), 0);
    for (auto [e, p, c] : w.reg.view<const Posicao, const Coletavel>().each())
        if (c.tipo == "arvore") ++arvores[static_cast<size_t>(static_cast<int>(p.v.y) / 64 * bx + static_cast<int>(p.v.x) / 64)];
    for (int y = 0; y < by; ++y)
        for (int x = 0; x < bx; ++x)
            if (const int n = arvores[static_cast<size_t>(y * bx + x)]; n >= 2 && n <= 10)
                nevoaBorda_.push_back({x * 64.0f + 32.0f + static_cast<float>(hashTile(x, y) % 24) - 12.0f, y * 64.0f + 40.0f});
    return nevoaBorda_;
}
const ke::SpriteRegion& WorldRenderer::spriteConstrucao(const World& w, const BuildingData& b) {
    const BuildingDef* d = w.def(b);
    if (!d) return rec_.regiao("?");
    if (!b.constructed) return rec_.regiao(std::format("obra_{}x{}", d->tamanho.x, d->tamanho.y));  // canteiro com andaimes
    // Era no lugar da construção (a onda de transformação chega a ela no seu tempo)
    const int era = w.eraEm(w.pontoPorta(b) - glm::vec2(0, 8));
    const auto nomes = spritesAparencia(*d, b.level, static_cast<KingdomEra>(era));
    if (rec_.temRegiao(nomes.front())) return rec_.regiao(nomes.front());
    return comEra(nomes.back(), era);
}

bool WorldRenderer::chamine(const World& w, const BuildingData& b, glm::vec2& saida) {
    const ke::AABB c = w.caixaConstrucao(b);
    const glm::vec2 topoSprite{(c.min.x + c.max.x) * 0.5f - 32.0f, c.max.y - 88.0f};
    // Fase 17: a chaminé de cada nível vem dos dados ("fumaca"); hoje só a casa do herdeiro tem
    const BuildingDef* d = w.def(b);
    if (!d || !b.constructed) return false;
    const auto it = d->fumaca.find(b.level);
    if (it == d->fumaca.end()) return false;
    saida = topoSprite + it->second;
    return true;
}

namespace {

// 1.21: nas bordas, o chão mais forte avança sobre o vizinho (grama > terra > lama > calçada > água); o muro não mistura
constexpr int PRIORIDADE_CHAO[T_QTD] = {5, 4, 3, 1, 2, 0};  // por terreno: grama, terra, lama, água, calçada, muro
constexpr int CHAO_DA_PRIORIDADE[T_QTD] = {T_MURO, T_AGUA, T_CALCADA, T_LAMA, T_TERRA, T_GRAMA};
// 1.24: o tom frio das ruínas abandonadas
const glm::vec4 FRIO_RUINA{0.84f, 0.89f, 1.0f, 1.0f};

struct Desenhavel {
    float y;
    const ke::SpriteRegion* sprite;
    glm::vec2 pos;
    bool espelhar = false;
    float piscar = 0.0f;
    std::function<void()> desenho;  // fase 16: peças compostas (estandartes com o brasão), no lugar do sprite
    glm::vec4 cor{1.0f};  // 1.16: criaturas tingidas
    float escala = 1.0f;
    std::optional<Pose> pose{};  // 1.32: gesto (os pés ficam no meio da base do sprite)
};

// Fase 16: bandeiras penduradas nas muralhas do castelo (canto do pano no sprite, a partir do canto de cima)
std::vector<glm::vec2> bandeirasCastelo(int nivel) {
    if (nivel == 2) return {{43, 62}};
    if (nivel == 3) return {{13, 78}, {133, 78}};
    if (nivel >= 4) return {{11, 76}, {134, 76}, {73, 57}};
    return {};
}

// 1.29: onde cada obra acende à noite, em pontos do mapa (as janelas de cada nível vêm dos dados, "luzes")
std::vector<glm::vec2> janelasDaObra(const World& w, const BuildingData& b, const ke::SpriteRegion& s) {
    const BuildingDef* d = w.def(b);
    if (!d || !b.constructed) return {};
    const auto it = d->luzes.find(b.level);
    if (it == d->luzes.end()) return {};
    const ke::AABB c = w.caixaConstrucao(b);
    const glm::vec2 canto{std::floor((c.min.x + c.max.x) * 0.5f - s.tamanho.x / 2), c.max.y - s.tamanho.y};
    std::vector<glm::vec2> pontos;
    for (const glm::vec2 p : it->second) pontos.push_back(canto + p);
    return pontos;
}

}

void WorldRenderer::desenhar(ke::Renderer2D& r, const World& w, const ke::Camera2D& cam, float tempo, const ke::ParticleSystem& part,
                             bool mostrarColisoes) {
    const glm::vec2 canto = cam.canto();
    const int lado = w.mapa.ladoTile();
    const int x0 = std::max(0, static_cast<int>(canto.x) / lado - 1), y0 = std::max(0, static_cast<int>(canto.y) / lado - 1);
    const int x1 = std::min(w.mapa.largura() - 1, static_cast<int>(canto.x + cam.vista.x) / lado + 1);
    const int y1 = std::min(w.mapa.altura() - 1, static_cast<int>(canto.y + cam.vista.y) / lado + 1);

    // 1) Terreno (só o que a câmera vê); com estilo, os tiles próprios da região (ou da Coroa Eterna)
    const std::string estilo = w.estiloVisual();
    const TabelaTiles* proprios = estilo.empty() ? nullptr : &tilesDoEstilo(estilo);
    const int quadroAgua = static_cast<int>(tempo * 2.0f);
    // Chão e era de cada tile à vista, com 1 de folga (as bordas olham os vizinhos)
    const int gx0 = x0 - 1, gy0 = y0 - 1, gl = x1 - x0 + 3, ga = y1 - y0 + 3;
    std::vector<int> chao(static_cast<size_t>(gl * ga), -1), eras(chao.size(), 0);
    for (int y = gy0; y < gy0 + ga; ++y)
        for (int x = gx0; x < gx0 + gl; ++x) {
            if (!w.mapa.dentro(x, y)) continue;
            const size_t i = static_cast<size_t>((y - gy0) * gl + x - gx0);
            eras[i] = w.eraNoTile({x, y});
            int terreno = std::min<int>(w.mapa.em(x, y).terreno, T_QTD - 1);
            if (eras[i] >= 2 && terreno == T_LAMA) terreno = T_CALCADA;  // no Reino Renascido as estradas são calçadas
            chao[i] = terreno;
        }
    auto chaoEm = [&](int x, int y) { return chao[static_cast<size_t>((y - gy0) * gl + x - gx0)]; };
    const Bordas* bordasProprias = estilo.empty() ? nullptr : &bordasDoEstilo(estilo);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const int era = eras[static_cast<size_t>((y - gy0) * gl + x - gx0)];
            const int terreno = chaoEm(x, y);
            // 1.29: a posição no mapa escolhe a variante, para tijolos e pedras continuarem de um tile para o outro
            const int v = terreno == T_AGUA ? x % 2 + y % 2 * 2 + quadroAgua % 4 * 4 : x % 4 + y % 4 * 4;
            const ke::SpriteRegion* s = proprios ? (*proprios)[terreno][v] : nullptr;
            const glm::vec2 pos{x * lado, y * lado};
            r.sprite(s ? *s : *tiles_[terreno][v][era], pos);
            // 1.21: bordas irregulares: cada vizinho de chão mais forte avança um pouco sobre este tile
            const int p = PRIORIDADE_CHAO[terreno];
            if (p == 0) continue;
            const int cima = chaoEm(x, y - 1), baixo = chaoEm(x, y + 1), esq = chaoEm(x - 1, y), dir = chaoEm(x + 1, y);
            const int diag[4] = {chaoEm(x - 1, y - 1), chaoEm(x + 1, y - 1), chaoEm(x - 1, y + 1), chaoEm(x + 1, y + 1)};
            const int lados[4] = {cima, baixo, esq, dir};
            const int vizinhoDoCanto[4][2] = {{cima, esq}, {cima, dir}, {baixo, esq}, {baixo, dir}};
            for (int q = p + 1; q < T_QTD; ++q) {  // do mais fraco ao mais forte, para o mais forte ficar por cima
                const int outro = CHAO_DA_PRIORIDADE[q];
                auto recorte = [&](int m) {
                    const ke::SpriteRegion* b = bordasProprias ? (*bordasProprias)[outro][m] : nullptr;
                    if (!b) b = bordas_[era][outro][m];
                    if (b) r.sprite(*b, pos);
                };
                for (int l = 0; l < 4; ++l)
                    if (lados[l] == outro) recorte(l * 3 + static_cast<int>(hashTile(x * 4 + l, y) % 3));
                for (int c = 0; c < 4; ++c)
                    if (diag[c] == outro && vizinhoDoCanto[c][0] != outro && vizinhoDoCanto[c][1] != outro) recorte(12 + c);
            }
        }

    // Enfeites só aparecem quando a era chega ao lugar deles
    // (e os da festa, só durante o festival)
    const std::vector<ke::AABB> obras = w.caixasDasObras();  // 1.23: montadas uma vez por quadro
    auto escondido = [&](entt::entity e, glm::vec2 p) {
        const auto* en = w.reg.try_get<Enfeite>(e);
        return en && (!w.enfeiteNaEra(*en, p) || World::dentroDeAlguma(obras, p));  // 1.23: o que ficou embaixo de uma obra some
    };

    // Fase 15: a terra dos canteiros é chão (fica por baixo de quem pisa nela)
    for (auto [e, p, v, c] : w.reg.view<const Posicao, const Visual, const Canteiro>().each())
        r.sprite(rec_.regiao(v.sprite), glm::floor(p.v + glm::vec2(-8.0f, -13.5f)));
    // 1.22: peças rentes ao chão (o píer), a partir do canto do tile
    for (auto [e, p, v] : w.reg.view<const Posicao, const Visual, const NoChao>().each())
        if (!escondido(e, p.v)) r.sprite(comEstilo(estilo, v.sprite, w.eraEm(p.v)), glm::floor(p.v));

    // 2) Sombras no chão
    const ke::SpriteRegion& sombra = rec_.regiao("sombra");
    for (auto [e, p, v] : w.reg.view<const Posicao, const Visual>().each()) {
        if (v.sprite.empty() || w.reg.all_of<Decoracao>(e) || !w.reg.all_of<Colisor>(e)) continue;
        r.sprite(sombra, {p.v.x - 8, p.v.y - 2});
    }
    r.sprite(sombra, {w.jogador.pos.x - 8, w.jogador.pos.y - 3});

    // 3) Objetos, construções e herói em ordem de profundidade
    std::vector<Desenhavel> lista;
    const glm::vec2 margemMin = canto - glm::vec2(96, 32), margemMax = canto + cam.vista + glm::vec2(96, 140);
    auto visivel = [&](glm::vec2 p) { return p.x > margemMin.x && p.x < margemMax.x && p.y > margemMin.y && p.y < margemMax.y; };
    for (auto [e, p, v] : w.reg.view<const Posicao, const Visual>().each()) {
        if (v.sprite.empty() || !visivel(p.v) || escondido(e, p.v) || w.reg.any_of<Canteiro, NoChao>(e)) continue;
        if (v.sprite.starts_with("estandarte_")) {  // fase 16: os estandartes levam o brasão da linhagem
            const glm::vec2 base = p.v + glm::vec2(0.0f, 2.0f);
            lista.push_back({p.v.y, nullptr, {}, false, 0.0f, [&r, &w, base, tempo, this] { desenharEstandarte(r, rec_, w.dadosCastelo(), w.brasao, base, tempo); }});
            continue;
        }
        const int era = w.eraEm(p.v);
        std::string nome = v.sprite;
        if (const auto* a = w.reg.try_get<Animado>(e))
            nome = std::format("{}_{}", a->base, static_cast<int>(tempo * a->fps + p.v.x) % a->quadros);
        if (const auto* tr = w.reg.try_get<TrocaPorEra>(e); tr && era >= tr->era) nome = tr->sprite;
        const ke::SpriteRegion& s = comEstilo(estilo, nome, era);
        const bool grande = w.reg.all_of<Decoracao>(e);
        glm::vec2 pos{p.v.x - s.tamanho.x / 2, p.v.y - s.tamanho.y + (grande ? 0 : 2)};
        if (v.tremor > 0.0f) pos.x += std::round(std::sin(tempo * 70.0f) * 1.5f);
        lista.push_back({p.v.y, &s, glm::floor(pos), false, v.piscar});
    }
    for (const auto& b : w.reino.construcoes) {
        if (!w.noVilarejo()) break;  // as construções do reino ficam no vilarejo
        if (w.funcaoDe(b) == "muralha") {
            // Fase 13: um trecho de muro por fileira e o portão no vão da estrada (ruínas no nível 1)
            const float x = b.tile.x * static_cast<float>(lado);
            for (int f = 0; f < 7; ++f) {
                if (f == 3 || f == 4) continue;
                const float base = (b.tile.y + f + 1) * static_cast<float>(lado);
                const int era = w.eraEm({x + 8, base});
                const ke::SpriteRegion& s = comEra(b.level < 2 ? "muralha_ruina" : std::format("muralha_n{}", std::min(b.level, 4)), era);
                lista.push_back({base, &s, {x + 8 - s.tamanho.x / 2.0f, base - s.tamanho.y}, false, 0.0f, {}, b.level < 2 ? FRIO_RUINA : glm::vec4(1.0f)});
            }
            if (b.level >= 2) {
                const float base = (b.tile.y + 5) * static_cast<float>(lado);
                const ke::SpriteRegion& s =
                    comEra(w.portaoDePe() ? std::format("portao_n{}", std::min(b.level, 4)) : "portao_quebrado", w.eraEm({x + 8, base}));
                lista.push_back({base - 8.0f, &s, {x + 8 - s.tamanho.x / 2.0f, base - s.tamanho.y}});
            }
            continue;
        }
        const ke::SpriteRegion& s = spriteConstrucao(w, b);
        const ke::AABB c = w.caixaConstrucao(b);
        const glm::vec2 cantoSprite{std::floor((c.min.x + c.max.x) * 0.5f - s.tamanho.x / 2), c.max.y - s.tamanho.y};
        // 1.24: o que ainda é ruína (o castelo, a cabana do herdeiro no nível 1) fica num tom frio
        const BuildingDef* dc = w.def(b);
        const bool ruina = b.level < 2 && dc && (dc->ruinas || dc->funcao == "casa");
        lista.push_back({c.max.y, &s, cantoSprite, false, 0.0f, {}, ruina ? FRIO_RUINA : glm::vec4(1.0f)});
        if (w.funcaoDe(b) == "castelo" && b.constructed)  // fase 16: as bandeiras da linhagem no alto das torres
            for (const glm::vec2 m : bandeirasCastelo(b.level))
                lista.push_back({c.max.y + 0.01f, nullptr, {}, false, 0.0f, [&r, &w, pano = cantoSprite + m, this] {
                                     r.retangulo(pano - glm::vec2(1, 2), {16, 2}, {0.29f, 0.23f, 0.16f, 1});  // a vara de onde o pano pende
                                     desenharPano(r, rec_, w.dadosCastelo(), w.brasao, pano);
                                 }});
    }
    for (auto [e, p, m, mv, a] : w.reg.view<const Posicao, const Morador, const Movimento, const Agenda>().each()) {
        if (a.dormindo || !visivel(p.v)) continue;
        // 1.32: no lugar da rotina, o gesto do que está fazendo; à toa, olha em volta
        const float fase = static_cast<float>(entt::to_integral(e) % 97u);
        const std::string acao = w.acaoDoMorador(e);
        const Pose pose = mv.andando ? Pose{} : poseAcao(acao, mv.dir, tempo, fase);
        const Direcao olha = acao == "conversar" || acao == "contar histórias" || acao == "vigiar" || acao == "patrulhar" || acao == "vender" ? olharEmVolta(mv.dir, tempo, fase) : mv.dir;
        const char* dir = olha == Direcao::Baixo ? "baixo" : olha == Direcao::Cima ? "cima" : "lado";
        const ke::SpriteRegion& s =
            rec_.regiao(std::format("npc_{}_{}_{}", m.id, dir, mv.andando ? static_cast<int>(mv.tempoAnim * 7.0f) % 4 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(8, 22)), olha == Direcao::Esquerda});
        lista.back().pose = pose;
    }
    for (auto [e, p, mv, a] : w.reg.view<const Posicao, const Movimento, const Aldeao>().each()) {
        if (a.dormindo || !visivel(p.v)) continue;
        const float fase = static_cast<float>(entt::to_integral(e) % 97u);
        const Pose pose = mv.andando ? Pose{} : poseParado(tempo, fase);
        const Direcao olha = mv.andando ? mv.dir : olharEmVolta(mv.dir, tempo, fase);
        const char* dir = olha == Direcao::Baixo ? "baixo" : olha == Direcao::Cima ? "cima" : "lado";
        const ke::SpriteRegion& s =
            rec_.regiao(std::format("aldeao_{}_{}_{}", a.variante, dir, mv.andando ? static_cast<int>(mv.tempoAnim * 7.0f) % 4 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(8, 22)), olha == Direcao::Esquerda});
        lista.back().pose = pose;
    }
    // 1.39: o emissário de um povo vizinho; enquanto ninguém o recebe, um aviso flutua por cima
    for (auto [e, p, mv, m] : w.reg.view<const Posicao, const Movimento, const Emissario>().each()) {
        if (!visivel(p.v)) continue;
        const float fase = static_cast<float>(entt::to_integral(e) % 97u);
        const Direcao olha = mv.andando ? mv.dir : olharEmVolta(mv.dir, tempo, fase);
        const char* dir = olha == Direcao::Baixo ? "baixo" : olha == Direcao::Cima ? "cima" : "lado";
        const ke::SpriteRegion& s = rec_.regiao(std::format("emissario_{}_{}_{}", m.povo, dir, mv.andando ? static_cast<int>(mv.tempoAnim * 7.0f) % 4 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(s.tamanho.x / 2.0f, s.tamanho.y - 2.0f)), olha == Direcao::Esquerda});
        lista.back().pose = mv.andando ? Pose{} : poseParado(tempo, fase);
        if (!w.diplomacia.visita.ouvida && !m.saindo)
            lista.push_back({p.v.y + 0.02f, nullptr, {}, false, 0.0f, [&r, b = glm::floor(p.v - glm::vec2(4, 36 + std::round(1.5f * std::sin(tempo * 4.0f))))] {
                                 r.retangulo(b, {8, 10}, {0.95f, 0.78f, 0.36f, 1.0f});
                                 r.contorno(b, {8, 10}, {0.1f, 0.07f, 0.05f, 1.0f});
                                 r.retangulo(b + glm::vec2(3, 2), {2, 4}, {0.1f, 0.07f, 0.05f, 1.0f});
                                 r.retangulo(b + glm::vec2(3, 7), {2, 1}, {0.1f, 0.07f, 0.05f, 1.0f});
                             }});
    }
    // 1.40: na terra de um povo: quem lidera, parado à espera, e quem passa (a roupa muda um pouco de tom)
    for (auto [e, p, l] : w.reg.view<const Posicao, const LiderPovo>().each()) {
        if (!visivel(p.v)) continue;
        const ke::SpriteRegion& s = rec_.regiao("chefe_" + l.povo);
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(s.tamanho.x / 2.0f, s.tamanho.y - 2.0f))});
        lista.back().pose = poseParado(tempo, 0.0f);
    }
    static const glm::vec4 TONS[] = {{1.0f, 1.0f, 1.0f, 1.0f}, {0.84f, 0.9f, 1.0f, 1.0f}, {1.0f, 0.88f, 0.76f, 1.0f}};
    for (auto [e, p, mv, v] : w.reg.view<const Posicao, const Movimento, const Vizinho>().each()) {
        if (v.dormindo || !visivel(p.v)) continue;
        const float fase = static_cast<float>(entt::to_integral(e) % 97u);
        const Direcao olha = mv.andando || v.falando > 0.0f ? mv.dir : olharEmVolta(mv.dir, tempo, fase);
        const char* dir = olha == Direcao::Baixo ? "baixo" : olha == Direcao::Cima ? "cima" : "lado";
        const ke::SpriteRegion& s = rec_.regiao(std::format("emissario_{}_{}_{}", v.povo, dir, mv.andando ? static_cast<int>(mv.tempoAnim * 7.0f) % 4 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(s.tamanho.x / 2.0f, s.tamanho.y - 2.0f)), olha == Direcao::Esquerda, 0.0f, {}, TONS[v.tom % 3]});
        lista.back().pose = mv.andando ? Pose{} : poseParado(tempo, fase);
    }
    // Fase 15: galinhas e vacas passeando no terreiro
    for (auto [e, p, a] : w.reg.view<const Posicao, const Animal>().each()) {
        if (!visivel(p.v)) continue;
        const ke::SpriteRegion& s = rec_.regiao(std::format("{}_{}", a.tipo, a.andando ? static_cast<int>(a.tempoAnim * 6.0f) % 2 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(s.tamanho.x / 2.0f, s.tamanho.y - 1.0f)), a.olhaEsquerda});
        lista.back().pose = poseAnimal(a.tipo, a.andando, a.tempoAnim, tempo, static_cast<float>(entt::to_integral(e) % 97u));
        if (a.olhaEsquerda) lista.back().pose->giro *= -1.0f;
    }
    // Inimigos: sprite de 2 quadros, virado para o lado em que andam; piscam ao levar golpe
    std::vector<std::pair<glm::vec2, float>> barras;  // vida dos feridos (desenhada por cima)
    // Fase 13: soldados dos postos no portão
    for (auto [e, p, s] : w.reg.view<const Posicao, const Soldado>().each()) {
        if (!visivel(p.v)) continue;
        const ke::SpriteRegion& sp = rec_.regiao(std::format("soldado_{}", s.andando ? static_cast<int>(s.tempoAnim * 7.0f) % 2 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &sp, glm::floor(p.v - glm::vec2(8, 22)), s.dir == Direcao::Esquerda, s.piscar});
        lista.back().pose = poseSoldado(s, tempo, static_cast<float>(entt::to_integral(e) % 97u));
        if (s.vida < s.vidaMax) barras.push_back({p.v - glm::vec2(0, 27), static_cast<float>(s.vida) / s.vidaMax});
    }
    // 1.25: sentinelas do dia fazendo a ronda
    for (auto [e, p, s] : w.reg.view<const Posicao, const Sentinela>().each()) {
        if (!visivel(p.v)) continue;
        const ke::SpriteRegion& sp = rec_.regiao(std::format("soldado_{}", s.andando ? static_cast<int>(s.tempoAnim * 7.0f) % 2 : 0));
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &sp, glm::floor(p.v - glm::vec2(8, 22)), s.dir == Direcao::Esquerda});
        if (!s.andando) lista.back().pose = poseParado(tempo, static_cast<float>(entt::to_integral(e) % 97u));
    }
    for (auto [e, p, i] : w.reg.view<const Posicao, const Inimigo>().each()) {
        if (!visivel(p.v)) continue;
        // 1.16: criatura nova pode usar o desenho de outra, tingido e noutro tamanho; queimando, fica alaranjada; na fase 2, avermelhada
        const InimigoDef* def = w.defInimigo(i.tipo);
        const std::string aparencia = def && !def->aparencia.empty() ? def->aparencia : i.tipo;
        const std::string base = std::format("inimigo_{}_", aparencia);
        const int q = def ? quadroInimigo(i, *def) : 0;
        const ke::SpriteRegion& parado = rec_.regiao(q == 1 && rec_.temRegiao(base + "passo") ? base + "passo" : base + std::to_string(q));  // 1.35: passo desenhado
        // 1.33: quadros próprios de ataque (1.35: das criaturas comuns também), virados para o alvo
        const std::string pose = def ? poseDesenhada(i, *def, glm::distance(w.jogador.pos, p.v) < (def->comportamento == "distancia" ? def->tiro.alcance : 48.0f)) : "";
        const std::string quadro = base + pose;
        const bool proprio = !pose.empty() && rec_.temRegiao(quadro);
        const ke::SpriteRegion& s = proprio ? rec_.regiao(quadro) : parado;
        const float esc = def ? def->escala : 1.0f;
        glm::vec4 tinta = def ? glm::vec4(def->tinta, 1.0f) : glm::vec4(1.0f);
        if (i.queimando > 0.0f) tinta *= glm::vec4(1.0f, 0.75f, 0.55f, 1.0f);
        if (i.fase == 2) tinta *= glm::vec4(1.0f, 0.7f + 0.15f * std::sin(tempo * 8.0f), 0.65f, 1.0f);
        const glm::vec2 tam = glm::vec2(s.tamanho) * esc;
        bool esquerda = i.dir == Direcao::Esquerda;
        if (proprio) {
            const bool noAlvo = !def->chefe && i.ataque > 0.0f && def->comportamento != "distancia";  // o alvo pode ser um soldado, e não o herói
            if (noAlvo) esquerda = std::abs(i.mira.x) > 0.1f ? i.mira.x < 0.0f : esquerda;
            else if (def->chefe || i.perseguindo) esquerda = w.jogador.pos.x < p.v.x;
        }
        // 1.19: o golpe em área avisado: o círculo do alcance no chão, enchendo até o golpe cair, e o chefe piscando
        float piscar = i.piscar;
        if (i.preparo > 0.0f && def && def->golpe.preparo > 0.0f) {
            const float raio = def->golpe.raio, prog = std::clamp(1.0f - i.preparo / def->golpe.preparo, 0.0f, 1.0f);
            auto circulo = [&](float rc, glm::vec4 c) {
                for (float y = -rc; y < rc; y += 2.0f) {
                    const float k = (y + 1.0f) / rc, meia = rc * std::sqrt(std::max(0.0f, 1.0f - k * k));
                    if (meia >= 1.0f) r.retangulo(glm::floor(p.v + glm::vec2(-meia, y)), {std::floor(meia * 2.0f), 2.0f}, c);
                }
            };
            circulo(raio, {0.9f, 0.15f, 0.05f, 0.16f});
            circulo(raio * prog, {1.0f, 0.3f, 0.1f, 0.22f + 0.2f * prog});
            if (static_cast<int>(tempo * 14.0f) % 2 == 0) piscar = std::max(piscar, 0.05f);
        }
        r.sprite(sombra, {std::floor(p.v.x) - 8, std::floor(p.v.y) - 3});
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(tam.x / 2, tam.y - 2.0f)), esquerda, piscar, {}, tinta, esc});
        const float fase = static_cast<float>(entt::to_integral(e) % 97u);
        if (proprio) lista.back().pose = poseDoQuadro(i, *def, pose, tempo, fase);
        else if (def) lista.back().pose = poseInimigo(i, *def, tempo, fase);
        if (i.vida < i.vidaMax) barras.push_back({p.v - glm::vec2(0, rec_.regiao(base + "0").tamanho.y * esc + 3.0f), static_cast<float>(i.vida) / i.vidaMax});
    }
    // 1.32: os derrotados caindo
    for (auto [e, p, c] : w.reg.view<const Posicao, const Caindo>().each()) {
        if (!visivel(p.v)) continue;
        const InimigoDef* def = w.defInimigo(c.tipo);
        const float k = c.tempo / c.duracao;
        const std::string nome = def ? std::format("inimigo_{}_", def->aparencia.empty() ? c.tipo : def->aparencia) : "soldado_";
        const bool proprio = def && rec_.temRegiao(nome + "caido"), chefe = def && def->chefe;  // 1.33: o chefe cai de joelhos e depois no chão; 1.35: os outros cambaleiam e caem
        const ke::SpriteRegion& s = rec_.regiao(nome + (!proprio ? "0" : k >= (chefe ? 0.35f : 0.2f) ? "caido" : chefe && rec_.temRegiao(nome + "joelhos") ? "joelhos" : "abalo"));
        const float esc = def ? def->escala : 1.0f, cai = c.vel.x < -1.0f || (std::abs(c.vel.x) <= 1.0f && c.dir == Direcao::Direita) ? -1.0f : 1.0f;
        const glm::vec2 tam = glm::vec2(s.tamanho) * esc;
        lista.push_back({p.v.y, &s, glm::floor(p.v - glm::vec2(tam.x / 2, tam.y - 2.0f)), c.dir == Direcao::Esquerda, 0.0f, {}, def ? glm::vec4(def->tinta, 1.0f) : glm::vec4(1.0f), esc});
        if (proprio) lista.back().pose = Pose{.alfa = 1.0f - std::clamp((k - (chefe ? 0.75f : 0.6f)) / (chefe ? 0.25f : 0.4f), 0.0f, 1.0f)};
        else lista.back().pose = poseQueda(def ? def->anima : "", k, cai, tam);
    }
    {
        const Jogador& j = w.jogador;
        const char* dir = j.dir == Direcao::Baixo ? "baixo" : j.dir == Direcao::Cima ? "cima" : "lado";
        const char* quem = w.herdeira() ? "heroina" : "heroi";  // 1.31
        std::string nome;
        if (j.acao > 0.0f && j.atacando) nome = std::format("{}_{}_espada_{}", quem, dir, j.acao > Jogador::DURACAO_ATAQUE * 0.5f ? 0 : 1);
        else if (j.acao > 0.0f) nome = std::format("{}_{}_golpe_{}", quem, dir, j.acao > Jogador::DURACAO_ACAO * 0.5f ? 0 : 1);
        else nome = std::format("{}_{}_{}", quem, dir, j.andando ? static_cast<int>(j.tempoAnim * 8.0f) % 4 : 0);
        const ke::SpriteRegion& s = rec_.regiao(nome);
        // Invulnerável depois de um golpe: pisca
        // 1.32: derrotado, cai e fica no chão até a tela escurecer
        if (j.vida > 0) ultimoDePe_ = tempo;
        const Pose pose = j.vida > 0 ? poseHeroi(j, tempo) : poseQueda("", std::clamp((tempo - ultimoDePe_) / 0.5f, 0.0f, 1.0f) * 0.5f, j.empurrao.x < 0.0f ? -1.0f : 1.0f, glm::vec2(s.tamanho));
        const bool some = j.vida > 0 && j.invulneravel > 0.0f && static_cast<int>(tempo * 20.0f) % 2 == 0;
        // 1.16: na esquiva, o herói fica translúcido e azulado; carregando o golpe, brilha cada vez mais
        glm::vec4 corHeroi{1.0f};
        if (j.esquiva > 0.0f) corHeroi = {0.7f, 0.85f, 1.0f, 0.55f};
        if (!some) lista.push_back({j.pos.y, &s, glm::floor(j.pos - glm::vec2(8, 22)), j.dir == Direcao::Esquerda, 0.0f, {}, corHeroi}), lista.back().pose = pose;
        if (j.esquiva > 0.0f)  // o rastro da esquiva
            for (int k = 1; k <= 2; ++k) {
                lista.push_back({j.pos.y - 0.1f * k, &s, glm::floor(j.pos - j.dirEsquiva * (8.0f * k) - glm::vec2(8, 22)), j.dir == Direcao::Esquerda, 0.0f, {}, {0.55f, 0.75f, 1.0f, 0.32f / k}});
                lista.back().pose = pose;
            }
        if (j.carga > 0.15f) {
            const float c = std::min(1.0f, j.carga / Jogador::CARGA_CHEIA);
            lista.push_back({j.pos.y + 0.1f, &s, glm::floor(j.pos - glm::vec2(8, 22)), j.dir == Direcao::Esquerda, c >= 1.0f ? 0.05f : 0.0f, {},
                             {1.0f, 0.85f, 0.4f, 0.25f + 0.35f * c}});
            lista.back().pose = pose;
        }
    }
    // 1.16: o chão em brasa do Golem (por baixo de tudo, pulsando)
    r.definirMistura(ke::Mistura::Aditiva);
    for (auto [e, p, b] : w.reg.view<const Posicao, const Brasa>().each()) {
        const float a = std::min(1.0f, b.vida) * (0.35f + 0.1f * std::sin(tempo * 9.0f + p.v.x));
        for (int k = 0; k < 3; ++k) {
            const float raio = b.raio * (1.0f - k * 0.3f);
            r.retangulo(glm::floor(p.v - glm::vec2(raio, raio * 0.5f)), {raio * 2, raio}, {1.0f, 0.35f + 0.15f * k, 0.05f, a * 0.5f});
        }
    }
    r.definirMistura(ke::Mistura::Normal);
    std::ranges::stable_sort(lista, {}, &Desenhavel::y);
    for (const auto& d : lista) {
        if (d.desenho) {
            d.desenho();
            continue;
        }
        if (d.pose) {
            const glm::vec2 tam = glm::vec2(d.sprite->tamanho) * d.escala;
            const auto cantos = cantosDaPose(*d.pose, d.pos + glm::vec2(tam.x * 0.5f, tam.y), tam);
            r.spriteCantos(*d.sprite, cantos, {d.cor.r, d.cor.g, d.cor.b, d.cor.a * d.pose->alfa}, d.espelhar);
            if (d.piscar > 0.0f) {
                r.definirMistura(ke::Mistura::Aditiva);
                r.spriteCantos(*d.sprite, cantos, {1, 1, 1, 0.7f}, d.espelhar);
                r.definirMistura(ke::Mistura::Normal);
            }
            continue;
        }
        r.sprite(*d.sprite, d.pos, d.cor, d.espelhar, d.escala);
        if (d.piscar > 0.0f) {
            r.definirMistura(ke::Mistura::Aditiva);
            r.sprite(*d.sprite, d.pos, {1, 1, 1, 0.7f}, d.espelhar, d.escala);
            r.definirMistura(ke::Mistura::Normal);
        }
    }
    for (const auto& [p, fr] : barras) {
        r.retangulo(glm::floor(p - glm::vec2(8, 0)), {16, 3}, {0.1f, 0.05f, 0.05f, 0.9f});
        r.retangulo(glm::floor(p - glm::vec2(7, -1)), {14 * fr, 1}, {0.85f, 0.2f, 0.2f, 1});
    }
    // 1.16: os tiros (um risco brilhante na cor de quem atirou, com um rastro)
    r.definirMistura(ke::Mistura::Aditiva);
    for (auto [e, p, pj] : w.reg.view<const Posicao, const Projetil>().each()) {
        const InimigoDef* def = w.defInimigo(pj.tipo);
        const glm::vec3 c = def ? def->tinta : glm::vec3(1.0f);
        const glm::vec2 rastro = glm::length(pj.vel) > 0.1f ? glm::normalize(pj.vel) : glm::vec2(1, 0);
        for (int k = 0; k < 4; ++k) r.retangulo(glm::floor(p.v - rastro * (k * 2.5f)) - 1.0f, {3, 3}, {c, 0.9f - k * 0.2f});
    }
    r.definirMistura(ke::Mistura::Normal);

    // Fase 15: linha de pesca da ponta da vara até a boia (que afunda quando o peixe morde)
    if (w.pescando()) {
        const Jogador& j = w.jogador;
        const glm::vec2 dv = j.dir == Direcao::Esquerda ? glm::vec2(-1, 0) : j.dir == Direcao::Direita ? glm::vec2(1, 0)
                             : j.dir == Direcao::Cima   ? glm::vec2(0, -1) : glm::vec2(0, 1);
        const glm::vec2 ponta = j.pos + glm::vec2(dv.x * 10.0f, -20.0f + dv.y * 4.0f);
        const bool morde = w.peixeMordendo();
        const glm::vec2 boia = w.boiaPesca() + glm::vec2(0, morde ? 2.0f + std::round(std::sin(tempo * 30.0f)) : std::round(std::sin(tempo * 3.0f) * 0.6f));
        // A linha cai num arco suave
        const int passos = 16;
        for (int k = 0; k <= passos; ++k) {
            const float u = static_cast<float>(k) / passos;
            const glm::vec2 q = glm::mix(ponta, boia, u) + glm::vec2(0, std::sin(u * 3.14159f) * (morde ? 1.0f : 5.0f));
            r.retangulo(glm::floor(q), {1, 1}, {0.85f, 0.85f, 0.8f, 0.8f});
        }
        r.retangulo(glm::floor(boia - glm::vec2(1, 2)), {3, 2}, {0.9f, 0.2f, 0.15f, 1});
        r.retangulo(glm::floor(boia - glm::vec2(1, 0)), {3, 1}, {0.95f, 0.95f, 0.9f, 1});
        if (morde) r.contorno(glm::floor(boia - glm::vec2(4, 2)), {9, 5}, {0.8f, 0.9f, 1.0f, 0.6f + 0.4f * std::sin(tempo * 20.0f)});
    }

    // 4) Partículas (poeira, lascas, cinzas)
    for (const auto& p : part.particulas()) {
        if (p.aditiva) continue;
        glm::vec4 c = p.cor;
        c.a *= std::clamp(p.vida / p.vidaMax * 1.5f, 0.0f, 1.0f);
        r.retangulo(glm::floor(p.pos), glm::vec2(p.tamanho), c);
    }

    // 5) Luz das tochas e brilhos (somados à cena)
    r.definirMistura(ke::Mistura::Aditiva);
    const ke::SpriteRegion& luz = rec_.regiao("luz");
    for (auto [e, p, l] : w.reg.view<const Posicao, const Luz>().each()) {
        if (!visivel(p.v) || escondido(e, p.v)) continue;
        if (const auto* c = w.reg.try_get<Coletavel>(e); c && c->esgotado) continue;  // veio minerado não brilha
        const float cint = 0.85f + 0.15f * std::sin(tempo * 9.0f + p.v.x) * std::sin(tempo * 5.3f + p.v.y);
        const float raio = l.raio * cint;
        r.sprite(luz, p.v + l.desloc - raio, glm::vec4(l.cor, 0.38f * cint), false, raio * 2.0f / 64.0f);
        r.sprite(luz, p.v + l.desloc - raio * 0.35f, glm::vec4(1.0f, 0.85f, 0.6f, 0.35f), false, raio * 0.7f / 64.0f);
    }
    // Vidro das janelas acesas à noite (o mapa de luz ilumina em volta; isto faz o vidro brilhar)
    const float escuro = w.relogio.escuridao();
    if (escuro > 0.0f && w.noVilarejo()) {
        for (const auto& b : w.reino.construcoes) {
            for (const glm::vec2 j : janelasDaObra(w, b, spriteConstrucao(w, b)))
                r.sprite(luz, j - 6.0f, {1.0f, 0.7f, 0.35f, 0.8f * escuro}, false, 12.0f / 64.0f);
        }
        // 1.24: as casas dos moradores acendem quando o dono está em casa acordado
        for (auto [e, p, v, jc] : w.reg.view<const Posicao, const Visual, const JanelasDeCasa>().each()) {
            if (!visivel(p.v) || !w.casaAcesa(jc.dono)) continue;
            const glm::vec2 cantoCasa = p.v - glm::vec2(rec_.regiao(v.sprite).tamanho.x / 2.0f, rec_.regiao(v.sprite).tamanho.y);
            for (const glm::vec2 j : jc.janelas) {  // halo quente em volta e o vidro aceso (como as tochas)
                r.sprite(luz, glm::floor(cantoCasa) + j - 26.0f, {1.0f, 0.7f, 0.35f, 0.45f * escuro}, false, 52.0f / 64.0f);
                r.sprite(luz, glm::floor(cantoCasa) + j - 5.0f, {1.0f, 0.85f, 0.55f, 0.9f * escuro}, false, 10.0f / 64.0f);
            }
        }
    }
    for (const auto& p : part.particulas()) {
        if (!p.aditiva) continue;
        glm::vec4 c = p.cor;
        c.a *= std::clamp(p.vida / p.vidaMax, 0.0f, 1.0f);
        r.retangulo(glm::floor(p.pos), glm::vec2(p.tamanho), c);
    }
    r.definirMistura(ke::Mistura::Normal);

    // 6) Névoa rasteira: manchas grandes e lentas (some conforme a era avança)
    const float nevoa = std::clamp(1.0f - w.reino.eraVisual + w.tempoAqui().nevoa, 0.0f, 1.0f);  // fase 18: e a neblina do dia
    if (nevoa > 0.01f) {
        for (int i = 0; i < 9; ++i) {
            const float vel = 4.0f + i * 1.3f;
            const float largura = w.tamanhoPixels().x + 400.0f;
            const float x = std::fmod(i * 173.0f + tempo * vel, largura) - 200.0f;
            const float y = std::fmod(i * 97.0f, w.tamanhoPixels().y) + std::sin(tempo * 0.2f + i) * 12.0f;
            const float esc = 3.0f + (i % 3);
            r.sprite(luz, {x, y}, {0.62f, 0.64f, 0.68f, 0.07f * nevoa}, false, esc);
        }
    }

    // 1.24: névoa na borda da floresta: mais densa de madrugada, rala de dia, e mais fraca conforme a era avança
    if (!w.infoAtual().subterranea) {
        const float h = w.relogio.minutos / 60.0f;
        const float hora = h >= 4.0f && h < 8.0f ? 1.0f : (h >= 19.0f || h < 4.0f) ? 0.7f : 0.3f;
        const float forca = 0.24f * hora * (1.0f - 0.2f * std::clamp(w.reino.eraVisual, 0.0f, 3.0f)) * (0.6f + 0.4f * nevoa + w.tempoAqui().nevoa);
        const auto& pontos = nevoaDaBorda(w);
        for (size_t i = 0; i < pontos.size(); ++i) {
            const glm::vec2 p = pontos[i] + glm::vec2(std::sin(tempo * 0.15f + i) * 10.0f, std::cos(tempo * 0.11f + i * 1.7f) * 4.0f);
            if (!visivel(p) && !visivel(p + glm::vec2(140.0f))) continue;
            r.sprite(luz, p - 80.0f, {0.66f, 0.7f, 0.76f, forca}, false, 160.0f / 64.0f);
        }
    }

    if (mostrarColisoes) {
        for (const auto& c : w.obstaculos()) r.contorno(c.min, c.max - c.min, {1, 0.2f, 0.2f, 0.9f});
        const ke::AABB j = w.jogador.caixa();
        r.contorno(j.min, j.max - j.min, {0.2f, 1, 0.3f, 1});
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (w.mapa.em(x, y).solido) r.retangulo({x * lado, y * lado}, {lado, lado}, {0.2f, 0.4f, 1.0f, 0.25f});
    }
}

void WorldRenderer::desenharLuzes(ke::Renderer2D& r, const World& w, const ke::Camera2D& cam, float tempo) {
    const ke::SpriteRegion& luz = rec_.regiao("luz");
    const glm::vec2 canto = cam.canto();
    r.definirMistura(ke::Mistura::Aditiva);
    for (auto [e, p, l] : w.reg.view<const Posicao, const Luz>().each()) {
        if (p.v.x < canto.x - 200 || p.v.x > canto.x + cam.vista.x + 200 || p.v.y < canto.y - 200 || p.v.y > canto.y + cam.vista.y + 200)
            continue;
        if (const auto* en = w.reg.try_get<Enfeite>(e);
            en && !w.enfeiteNaEra(*en, p.v))
            continue;
        if (const auto* c = w.reg.try_get<Coletavel>(e); c && c->esgotado) continue;
        const float cint = 0.9f + 0.1f * std::sin(tempo * 8.0f + p.v.x) * std::sin(tempo * 4.7f + p.v.y);
        const float raio = l.raio * 1.8f * cint;
        // Na Alta Fantasia as tochas viram chama mágica azul
        const bool magica = w.reg.all_of<Animado>(e) && w.reg.get<Animado>(e).base == "tocha" && w.eraEm(p.v) >= 3;
        const glm::vec3 corLuz = magica ? glm::vec3(0.45f, 0.7f, 1.0f) : l.cor;
        r.sprite(luz, p.v + l.desloc - raio, glm::vec4(corLuz * 1.2f, 1.0f), false, raio * 2.0f / 64.0f);
        r.sprite(luz, p.v + l.desloc - raio * 0.5f, glm::vec4(1.0f, 0.9f, 0.7f, 0.9f), false, raio / 64.0f);
    }
    // 1.33: a luz do chefe derrotado se apaga junto com o corpo
    for (auto [e, p, c] : w.reg.view<const Posicao, const Caindo>().each()) {
        const InimigoDef* def = w.defInimigo(c.tipo);
        if (!def || !def->chefe) continue;
        const float k = 1.0f - 0.9f * std::clamp(c.tempo / c.duracao, 0.0f, 1.0f);
        r.sprite(luz, p.v - glm::vec2(0, 10) - 48.0f, {0.95f * k, 0.6f * k, 0.5f * k, 0.9f}, false, 96.0f / 64.0f);
    }
    // Criaturas: olhos das sombras e a aura do chefe (para não sumirem no breu)
    for (auto [e, p, i] : w.reg.view<const Posicao, const Inimigo>().each()) {
        if (i.tipo == "sombra") r.sprite(luz, p.v - glm::vec2(0, 8) - 14.0f, {0.6f, 0.3f, 0.8f, 0.8f}, false, 28.0f / 64.0f);
        else if (i.tipo == "cavaleiro_caido") {
            const float pulso = 0.8f + 0.2f * std::sin(tempo * 3.0f);
            r.sprite(luz, p.v - glm::vec2(0, 20) - 48.0f * pulso, {0.9f, 0.2f, 0.15f, 0.9f}, false, 96.0f * pulso / 64.0f);
        } else if (i.tipo == "golem_cinzas") {
            // Brasa no peito: mais fraca quando ele se rende
            const float pulso = (i.rendido ? 0.55f : 0.85f) + 0.15f * std::sin(tempo * (i.rendido ? 1.5f : 4.0f));
            r.sprite(luz, p.v - glm::vec2(0, 22) - 52.0f * pulso, {1.0f, 0.45f, 0.15f, 0.9f}, false, 104.0f * pulso / 64.0f);
        } else if (i.tipo == "aranha") {
            r.sprite(luz, p.v - glm::vec2(0, 6) - 10.0f, {0.4f, 0.9f, 0.6f, 0.7f}, false, 20.0f / 64.0f);
        }
    }
    // Janelas acesas das casas reconstruídas
    for (const auto& b : w.reino.construcoes) {
        if (!w.noVilarejo()) break;
        const std::vector<glm::vec2> jans = janelasDaObra(w, b, spriteConstrucao(w, b));
        const float raio = jans.size() > 3 ? 18.0f : 26.0f;  // muitas janelas juntas: cada uma ilumina menos
        for (const glm::vec2 j : jans) r.sprite(luz, j - raio, {1.0f, 0.75f, 0.4f, 0.9f}, false, raio * 2.0f / 64.0f);
    }
    // 1.36: a chama azul do Farol da Linhagem, de qualquer lugar da vila
    if (w.noVilarejo())
        if (const BuildingData* fa = w.obraDoTipo("farol"); fa && fa->constructed && fa->level >= 3) {
            const float pulso = 0.94f + 0.06f * std::sin(tempo * 2.2f);
            const glm::vec2 c = w.pontoPorta(*fa) - glm::vec2(0, 108);
            r.sprite(luz, c - 110.0f * pulso, {0.5f, 0.78f, 1.2f, 0.95f}, false, 220.0f * pulso / 64.0f);
        }
    // 1.24: a luz das casas dos moradores que estão em casa acordados
    if (w.noVilarejo())
        for (auto [e, p, v, jc] : w.reg.view<const Posicao, const Visual, const JanelasDeCasa>().each()) {
            if (!w.casaAcesa(jc.dono)) continue;
            const glm::vec2 cantoCasa = p.v - glm::vec2(rec_.regiao(v.sprite).tamanho.x / 2.0f, rec_.regiao(v.sprite).tamanho.y);
            for (const glm::vec2 j : jc.janelas) r.sprite(luz, glm::floor(cantoCasa) + j - 60.0f, {1.2f, 0.86f, 0.46f, 1.0f}, false, 120.0f / 64.0f);
        }
    // O herói carrega uma luz fraquinha (para não andar no breu total); mais forte nas regiões escuras
    const float minimo = w.escuridaoMinAtual();
    const float raioHeroi = minimo > 0.7f ? 84.0f : minimo > 0.3f ? 60.0f : 40.0f;
    r.sprite(luz, w.jogador.pos - glm::vec2(0, 10) - raioHeroi, {0.6f, 0.58f, 0.66f, 0.7f}, false, raioHeroi * 2.0f / 64.0f);
    r.definirMistura(ke::Mistura::Normal);
}

void WorldRenderer::desenharAlvo(ke::Renderer2D& r, const ke::BitmapFont& f, const World& w, float tempo) {
    const AlvoInteracao& a = w.alvo();
    if (a.tipo == TipoInteracao::Nenhuma) return;
    glm::vec2 topo = a.ponto - glm::vec2(0, 18);
    if (a.tipo == TipoInteracao::Conversar || a.tipo == TipoInteracao::Receber || a.tipo == TipoInteracao::Liderar || a.tipo == TipoInteracao::Vizinhar) {
        topo = w.reg.get<Posicao>(a.entidade).v - glm::vec2(0, 28);
    } else if (a.tipo == TipoInteracao::Construcao) {
        if (const BuildingData* b = w.reino.construcao(w.reg.get<ConstrucaoRef>(a.entidade).id)) topo = w.pontoPorta(*b) - glm::vec2(0, 30);
    } else if (const auto* v = w.reg.try_get<Visual>(a.entidade)) {
        topo.y = w.reg.get<Posicao>(a.entidade).v.y - rec_.regiao(v->sprite).tamanho.y - 4.0f;
    }
    // Setinha que flutua
    const float b = std::round(std::sin(tempo * 5.0f) * 1.5f);
    const glm::vec4 ouro{0.95f, 0.78f, 0.36f, 1.0f};
    for (int i = 0; i < 4; ++i) r.retangulo({std::floor(topo.x) - 3 + i, std::floor(topo.y) + b + i}, {7 - 2 * i, 1}, ouro);
    const std::string texto = "E  " + a.rotulo;
    const float l = static_cast<float>(f.largura(texto));
    const glm::vec2 p{std::floor(topo.x - l / 2), std::floor(topo.y - 12 + b)};
    r.retangulo(p - glm::vec2(3, 2), {l + 6, 12}, {0.05f, 0.04f, 0.04f, 0.75f});
    r.retangulo(p - glm::vec2(3, 2), {10, 12}, {0.45f, 0.36f, 0.22f, 0.9f});
    f.desenhar(r, texto, p, {0.92f, 0.88f, 0.80f, 1.0f});
}

}
