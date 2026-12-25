#include "Eras.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <random>
#include <regex>

namespace gen {

namespace {

struct Hsv {
    float h, s, v;  // h em graus
};

Hsv paraHsv(int r, int g, int b) {
    const float R = r / 255.0f, G = g / 255.0f, B = b / 255.0f;
    const float mx = std::max({R, G, B}), mn = std::min({R, G, B}), d = mx - mn;
    float h = 0.0f;
    if (d > 1e-5f) {
        if (mx == R) h = 60.0f * std::fmod((G - B) / d, 6.0f);
        else if (mx == G) h = 60.0f * ((B - R) / d + 2.0f);
        else h = 60.0f * ((R - G) / d + 4.0f);
    }
    if (h < 0) h += 360.0f;
    return {h, mx > 1e-5f ? d / mx : 0.0f, mx};
}

Cor deHsv(Hsv c, int a) {
    c.s = std::clamp(c.s, 0.0f, 1.0f);
    c.v = std::clamp(c.v, 0.0f, 1.0f);
    const float C = c.v * c.s, X = C * (1 - std::abs(std::fmod(c.h / 60.0f, 2.0f) - 1)), m = c.v - C;
    float r = 0, g = 0, b = 0;
    const int seg = static_cast<int>(c.h / 60.0f) % 6;
    if (seg == 0) r = C, g = X;
    else if (seg == 1) r = X, g = C;
    else if (seg == 2) g = C, b = X;
    else if (seg == 3) g = X, b = C;
    else if (seg == 4) r = X, b = C;
    else r = C, b = X;
    auto f = [](float v) { return static_cast<Cor>(std::clamp(static_cast<int>(std::lround(v * 255)), 0, 255)); };
    return f(r + m) | (f(g + m) << 8) | (f(b + m) << 16) | (static_cast<Cor>(a) << 24);
}

enum class Tipo { Grama, Terra, Lama, Agua, Pedra, Arvore, Predio, Tocha, Outro };

Tipo tipoDe(const std::string& n) {
    if (n.starts_with("terreno_0_")) return Tipo::Grama;
    if (n.starts_with("terreno_1_") || n.starts_with("campo_n")) return Tipo::Terra;  // horta é terra arada, não pedra
    if (n.starts_with("terreno_2_")) return Tipo::Lama;
    if (n.starts_with("terreno_3_")) return Tipo::Agua;
    if (n.starts_with("terreno_")) return Tipo::Pedra;
    if (n.starts_with("arvore_") || n.starts_with("arbusto_") || n.starts_with("pinheiro_") || n.starts_with("outono_") || n.starts_with("capim_"))
        return Tipo::Arvore;
    if (n.starts_with("tocha_") || n.starts_with("braseiro_")) return Tipo::Tocha;
    if (n.starts_with("rocha_") || n.starts_with("tumulo_") || n == "poco") return Tipo::Pedra;
    return Tipo::Predio;
}

// O que ganha versão por era: terreno, vegetação, pedras, tochas e todas as construções do reino
bool evolui(const std::string& n) {
    static const char* prefixos[] = {"terreno_", "arvore_", "arbusto_", "toco", "rocha_", "tumulo_", "tocha_", "cerca_", "castelo_ruina",
                                     "poco", "barraco", "casa_n", "moradia_n", "taverna_n", "mercado_n", "capela_n", "forja_n", "posto_n",
                                     "torre_n", "campo_n", "memorial_n", "jardim_n", "estatua_n", "muralha_", "portao_", "guilda_n",
                                     "galinheiro_n", "curral_n", "castelo_n", "banca", "banco", "carroca", "mural", "braseiro_",  // 1.22
                                     "pier", "barril", "caixote", "lenha", "pinheiro_", "outono_", "tronco_caido", "capim_", "flores_",  // 1.23
                                     "cogumelos", "ferramentas", "horta_velha", "espantalho"};  // as grandes obras (1.36) só existem na última era: ficam com a cor da arte
    for (const char* p : prefixos)
        if (n.starts_with(p)) return true;
    return false;
}

// Uma era: cor mais viva e clara a cada passo; pedra vai embranquecendo; a última ganha brilho mágico
Img recolorir(const Img& o, int era, Tipo tipo, uint32_t semente) {
    Img t = o;
    std::mt19937 r(semente);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    const float k = era / 3.0f;
    struct Flor { int x, y; Cor c; };
    std::vector<Flor> flores2x;
    for (int y = 0; y < t.h; ++y) {
        for (int x = 0; x < t.w; ++x) {
            const Cor c = t.em(x, y);
            const int a = alfaDe(c);
            if (a == 0) continue;
            Hsv h = paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255);
            if (h.v < 0.09f) continue;  // contorno fica
            // 1.28: no chão de grama todo tom esverdeado conta (a grama em 2x é pouco saturada: sem isso ficava em manchas)
            const bool planta = (tipo == Tipo::Grama || tipo == Tipo::Arvore) && o.densidade > 1;  // a arte em 1x continua como antes
            const bool verde = (h.h > 65 && h.h < 175 && h.s > 0.12f) || (planta && h.h > 38 && h.h < 175 && h.v > 0.12f);
            const bool cinza = h.s < 0.16f;
            const bool madeira = h.h >= 12 && h.h <= 50 && h.s >= 0.16f;
            const bool laranja = h.h < 55 && h.s > 0.45f && h.v > 0.5f;
            const bool frio = h.h >= 175 && h.h <= 265 && h.s > 0.06f;
            if (tipo == Tipo::Predio) {
                // Construções: o musgo some, os tons frios esquentam e a parede clareia
                if (verde && h.h < 160) {
                    if (era >= 2) h.h = 35.0f, h.s *= 0.35f, h.v *= 1.15f;
                    else h.s *= 0.6f;
                } else if (frio || verde) {
                    // Girar o matiz de azul até laranja passaria pelo verde: tira a cor e troca direto
                    if (era == 1) h.s *= 0.6f;
                    else h.h = 30.0f, h.s = std::min(0.55f, h.s * (0.6f + 0.4f * k));
                }
                h.v = h.v + (1.0f - h.v) * (cinza ? 0.25f : 0.12f) * k;  // pedra clareia mais que madeira
                if (cinza && era >= 2) h.h = 40.0f, h.s = 0.05f * k;
                t.px(x, y, deHsv(h, a));
                if (cinza && era == 3 && u(r) < 0.003f) t.px(x, y, hex("#e8c860"));  // detalhes dourados
                continue;
            }
            if (verde) {
                h.h += (115.0f - h.h) * (planta ? 0.6f : 0.35f) * k;  // verde mais fresco (a arte em 2x parte de um verde-oliva)
                h.s *= 1.0f + 0.45f * k;
                h.v *= 1.0f + 0.35f * k;
                if (planta) h.s = std::max(h.s, 0.12f + 0.26f * k);  // 1.28: a arte em 2x é pouco saturada; sem isso não esverdeia
            } else if (tipo == Tipo::Tocha && laranja && era == 3) {
                h.h = 195.0f + (h.h - 30.0f) * 0.5f;  // chama mágica azul
            } else if (tipo == Tipo::Agua) {
                h.s *= 1.0f + 0.4f * k;
                h.v *= 1.0f + 0.45f * k;
            } else if (cinza && tipo != Tipo::Terra) {
                h.v = h.v + (1.0f - h.v) * 0.22f * k;  // pedra clareando até o branco
                if (era >= 2) h.h = 40.0f, h.s = 0.05f * k;
            } else if (madeira) {
                h.s *= 1.0f + 0.15f * k;
                h.v *= 1.0f + 0.18f * k;
            } else {
                h.s *= 1.0f + 0.2f * k;
                h.v *= 1.0f + 0.15f * k;
            }
            t.px(x, y, deHsv(h, a));
            // Detalhes que só aparecem com o tempo
            const float sorte = u(r);
            const int d = std::max(1, o.densidade);  // 1.28: na arte em 2x a flor é um bloco d×d, com a mesma chance por unidade
            if (tipo == Tipo::Grama && era >= 1 && x % d == 0 && y % d == 0 && sorte < 0.0045f * era) {
                static const char* flores[] = {"#f0e6d0", "#e8a0c0", "#f0d060", "#a0c0f0"};
                flores2x.push_back({x, y, hex(flores[r() % (era >= 2 ? 4 : 2)])});  // pintadas no fim (o laço ainda passa pelos vizinhos)
            } else if (tipo == Tipo::Arvore && verde && era >= 2 && sorte < 0.05f) {
                t.px(x, y, era == 3 && sorte < 0.02f ? hex("#c8f0ff") : hex("#f0b0d0"));  // flores e brilho
            } else if (tipo == Tipo::Agua && era == 3 && sorte < 0.01f) {
                t.px(x, y, hex("#d8f4ff"));  // cintilar
            }
        }
    }
    const int d = std::max(1, o.densidade);
    for (const Flor& f : flores2x)
        for (int fy = 0; fy < d && f.y + fy < t.h; ++fy)
            for (int fx = 0; fx < d && f.x + fx < t.w; ++fx) t.px(f.x + fx, f.y + fy, f.c);
    return t;
}

}

std::vector<std::pair<std::string, Img>> gerarEras(const std::vector<std::pair<std::string, Img>>& base) {
    std::vector<std::pair<std::string, Img>> novos;
    uint32_t semente = 9000;
    for (const auto& [nome, img] : base) {
        if (!evolui(nome)) continue;
        const Tipo tipo = tipoDe(nome);
        for (int era = 1; era <= 3; ++era) novos.emplace_back(std::format("{}_e{}", nome, era), recolorir(img, era, tipo, ++semente));
    }
    return novos;
}

// ---------- 1.40: a terra dos povos ----------

namespace {

// Neve no chão: o relevo do tile original vira sombra azulada; na terra batida, a neve só cobre em parte
Img nevar(const Img& o, float cobre) {
    Img t = o;
    float media = 0.0f;
    for (const Cor c : o.p) media += paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255).v;
    media /= static_cast<float>(std::max<size_t>(1, o.p.size()));
    for (Cor& c : t.p) {
        const Hsv h = paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255);
        const float rel = std::clamp((h.v - media) * 1.5f, -0.16f, 0.12f);
        const Cor neve = deHsv({214.0f, 0.10f - rel * 0.35f, 0.80f + rel}, 255);
        // na terra, os altos (mais claros) guardam mais neve do que os buracos
        c = misturar(c, neve, std::clamp(cobre + (cobre < 1.0f ? rel * 2.2f : 0.0f), 0.0f, 1.0f));
    }
    return t;
}

// Neve por cima de plantas e pedras: o que está virado para o céu (o alto de cada galho) fica branco
Img nevarObjeto(const Img& o, int camada) {
    Img t = o;
    for (int x = 0; x < o.w; ++x)
        for (int y = 0; y < o.h; ++y) {
            const Cor c = o.em(x, y);
            if (alfaDe(c) < 200) continue;
            const Hsv h = paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255);
            if (h.v < 0.10f) continue;  // o contorno fica
            int ate = 0;  // quantos pixels até o alto deste galho: ar ou o contorno escuro
            while (ate <= camada) {
                const Cor a = o.em(x, y - ate - 1);
                if (alfaDe(a) < 60 || paraHsv(a & 255, (a >> 8) & 255, (a >> 16) & 255).v < h.v * 0.55f) break;
                ++ate;
            }
            const bool tronco = h.h < 50.0f && h.s > 0.25f;
            if (ate < camada && !tronco) t.px(x, y, deHsv({212.0f, 0.06f + 0.05f * ate / camada, 0.95f - 0.16f * ate / camada}, alfaDe(c)));
        }
    return t;
}

// O relevo da lama vira rocha: cinza-azulada, com os sulcos mais fundos (a serra de Pedra-Funda, que não é de tijolo)
Img empedrar(const Img& o) {
    Img t = o;
    float media = 0.0f;
    for (const Cor c : o.p) media += paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255).v;
    media /= static_cast<float>(std::max<size_t>(1, o.p.size()));
    for (Cor& c : t.p) {
        const float v = paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255).v;
        c = deHsv({218.0f, 0.12f, std::clamp(0.27f + (v - media) * 1.6f, 0.08f, 0.6f)}, 255);
    }
    return t;
}

// Pano claro vira pano queimado: quase preto, com um resto de vermelho
Img queimar(const Img& o) {
    Img t = o;
    for (Cor& c : t.p) {
        if (alfaDe(c) == 0) continue;
        Hsv h = paraHsv(c & 255, (c >> 8) & 255, (c >> 16) & 255);
        const bool neve = h.s < 0.16f && h.v > 0.6f;
        const bool faixa = (h.h < 22.0f || h.h > 340.0f) && h.s > 0.45f;
        if (faixa) h = {356.0f, 0.72f, h.v * 0.72f};
        else h = {8.0f, neve ? 0.05f : 0.16f, h.v * (neve ? 0.35f : 0.36f)};
        c = deHsv(h, alfaDe(c));
    }
    return t;
}

}

std::vector<std::pair<std::string, Img>> gerarTerrasDosPovos(const std::vector<std::pair<std::string, Img>>& base) {
    std::vector<std::pair<std::string, Img>> novos;
    for (const auto& [nome, img] : base) {
        if (nome.starts_with("terreno_0_")) novos.emplace_back("norte_" + nome, nevar(img, 1.0f));
        else if (nome.starts_with("terreno_1_") || nome.starts_with("terreno_2_")) {
            if (nome[8] == '2') novos.emplace_back("serra_terreno_5" + nome.substr(9), empedrar(img));
            novos.emplace_back("norte_" + nome, nevar(img, 0.45f));
        }
        else if (nome == "pinheiro_0" || nome == "pinheiro_1") novos.emplace_back("norte_" + nome, nevarObjeto(img, 2 * img.densidade));
        else if (nome == "rocha_0" || nome == "rocha_1" || nome == "tronco_caido" || nome == "lenha") novos.emplace_back("norte_" + nome, nevarObjeto(img, 2 * img.densidade));
        else if (nome == "povo_tribos_tenda") novos.emplace_back("povo_culto_tenda", queimar(img));
    }
    return novos;
}

// ---------- 1.21: bordas irregulares entre chãos ----------

namespace {

// Quanto a franja avança ao longo do lado (16 posições): 4 px nas pontas, para emendar com o tile do lado
// (qualquer que seja a variante dele), e ondulando no meio
std::array<int, 16> perfil(int variante) {
    std::mt19937 r(7100 + variante);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    const float fase = u(r) * 3.14f, freq = 1.0f + variante;
    std::array<int, 16> p{};
    for (int i = 0; i < 16; ++i) {
        const float meio = std::sin(3.14159f * (i + 0.5f) / 16.0f);  // 0 nas pontas, 1 no meio
        const float onda = 2.2f * std::sin(6.2832f * freq * i / 16.0f + fase) + 0.8f * u(r);
        p[i] = std::clamp(static_cast<int>(std::lround(4.0f + meio * onda)), 2, 7);
    }
    return p;
}

// O recorte m do tile: o chão até a beirada irregular e, logo depois dela, uma sombrinha
Img recortar(const Img& tile, int m) {
    // 1.28: o tile pode ter densidade 2 (32×32 pixels para 16×16 unidades); a forma do recorte é a mesma, em unidades
    const int d = std::max(1, tile.densidade), n = 16 * d;
    Img t(n, n);
    t.densidade = d;
    const Cor sombra = hex("#000000", 70);
    if (m < 12) {
        const int lado = m / 3;
        const auto p = perfil(m % 3);
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                const int ux = x / d, uy = y / d;  // em unidades
                const int ao = lado < 2 ? ux : uy;  // posição ao longo do lado
                const int dentro = lado == 0 ? uy : lado == 1 ? 15 - uy : lado == 2 ? ux : 15 - ux;  // distância do vizinho
                if (dentro < p[ao] - 1 || (dentro == p[ao] - 1 && (ux * 7 + uy * 13 + m) % 5 != 0)) t.px(x, y, tile.em(x, y));
                else if (dentro <= p[ao]) t.px(x, y, sombra);
            }
        return t;
    }
    const int c = m - 12;
    const bool cima = c < 2, esquerda = c % 2 == 0;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const float dx = (esquerda ? x : n - 1 - x) / static_cast<float>(d) + 0.5f / d, dy = (cima ? y : n - 1 - y) / static_cast<float>(d) + 0.5f / d;
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (dist < 4.6f) t.px(x, y, tile.em(x, y));
            else if (dist < 5.6f) t.px(x, y, sombra);
        }
    return t;
}

}

std::vector<std::pair<std::string, Img>> gerarBordas(const std::vector<std::pair<std::string, Img>>& base) {
    // A variante 0 de cada chão que avança sobre outro (a água e o muro nunca avançam), em toda era e estilo
    static const std::regex tile(R"((^|_)terreno_[0124]_0(_e[1-3])?$)");
    std::vector<std::pair<std::string, Img>> novos;
    for (const auto& [nome, img] : base) {
        if (img.w != 16 * img.densidade || img.h != 16 * img.densidade || !std::regex_search(nome, tile)) continue;
        for (int m = 0; m < 16; ++m) novos.emplace_back(std::format("{}_b{}", nome, m), recortar(img, m));
    }
    return novos;
}
}
