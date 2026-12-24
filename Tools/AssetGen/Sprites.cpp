#include "Sprites.h"

#include <cmath>
#include <array>
#include <cstdio>
#include <format>
#include <fstream>
#include <numbers>

#include <nlohmann/json.hpp>

namespace gen {

namespace {

using Lista = std::vector<std::pair<std::string, Img>>;
const Cor CONTORNO = hex("#16110f");

// ---------- Terreno (16×16) ----------

Img grama(int v) {
    std::mt19937 r(100 + v);
    Img t(16, 16);
    // Grama verde e cheia (a era sombria é natureza engolindo as ruínas, não terra morta)
    t.rect(0, 0, 16, 16, hex("#33502e"));
    t.salpicar(r, 40, hex("#2b4527"));
    t.salpicar(r, 22, hex("#3d5e35"));
    std::uniform_int_distribution<int> d(0, 15);
    for (int k = 0; k < 6; ++k) {  // tufos de capim
        const int x = d(r), y = d(r) | 1;
        t.px(x, y, hex("#4a6e3e"));
        t.px(x, y - 1, hex("#557a46"));
        t.px(x + 1, y, hex("#223a20"));
    }
    if (v == 2) t.salpicar(r, 4, hex("#8a8a4c"));   // capim amarelado
    if (v == 3) {                                    // florzinhas brancas
        t.px(d(r), d(r), hex("#d8d8c8"));
        t.px(d(r), d(r), hex("#c8b8d8"));
    }
    return t;
}

Img terra(int v) {
    std::mt19937 r(200 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#4e4237"));
    t.salpicar(r, 30, hex("#42382f"));
    t.salpicar(r, 14, hex("#5b4e42"));
    std::uniform_int_distribution<int> d(1, 14);
    for (int k = 0; k < 2 + v % 2; ++k) {  // pedrinhas
        const int x = d(r), y = d(r);
        t.px(x, y, hex("#6d645b"));
        t.px(x + 1, y, hex("#5f574f"));
        t.px(x, y + 1, hex("#352d26"));
    }
    return t;
}

Img lama(int v) {
    std::mt19937 r(300 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#40382f"));
    t.salpicar(r, 28, hex("#352e27"));
    t.salpicar(r, 12, hex("#4c4339"));
    for (int x = 0; x < 16; ++x) {  // sulcos de carroça
        if ((x + v) % 5 != 0) t.px(x, 4 + (v & 1), hex("#342d27"));
        if ((x + v * 3) % 6 != 0) t.px(x, 11 - (v & 1), hex("#342d27"));
    }
    if (v % 2 == 0) {  // poça
        const int cx = 5 + v * 2, cy = 8;
        t.elipse(cx, cy, 3, 1, hex("#323a40"));
        t.px(cx - 1, cy - 1, hex("#56626a"));
        t.px(cx, cy - 1, hex("#4a555e"));
    }
    return t;
}

Img agua(int v) {
    std::mt19937 r(400);  // mesma base em todos os quadros: só as ondas andam
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#26323c"));
    t.salpicar(r, 20, hex("#202a33"));
    for (int k = 0; k < 4; ++k) {
        const int y = (k * 4 + 1) % 16;
        const int x = (k * 7 + v * 3) % 16;
        for (int i = 0; i < 3; ++i) t.px((x + i) % 16, y, hex("#3d505e"));
        t.px((x + 1) % 16, (y + 15) % 16, hex("#4d6170"));
    }
    return t;
}

Img calcada(int v) {
    std::mt19937 r(500 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#3d3b38"));  // juntas
    std::uniform_int_distribution<int> falta(0, 9), tom(-6, 6);
    for (int fy = 0; fy < 4; ++fy) {
        const int desl = (fy % 2) * 3;
        for (int fx = -1; fx < 3; ++fx) {
            const int x = fx * 6 + desl, y = fy * 4;
            if ((v == 1 || v == 3) && falta(r) < 2) {  // pedra arrancada: aparece a terra
                t.rect(x + 1, y + 1, 4, 2, hex("#4a3f35"));
                continue;
            }
            const Cor base = clarear(hex("#5a5752"), tom(r) / 100.0f);
            t.rect(x + 1, y + 1, 5, 3, base);
            t.rect(x + 1, y + 1, 5, 1, clarear(base, 0.12f));
            t.px(x + 5, y + 3, clarear(base, -0.15f));
        }
    }
    t.salpicar(r, 5, hex("#4c5644"));  // musgo
    return t;
}

Img muro(int v) {
    std::mt19937 r(600 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#44413d"));
    for (int fy = 0; fy < 4; ++fy)
        for (int fx = -1; fx < 3; ++fx) {
            const int x = fx * 7 + (fy % 2) * 3, y = fy * 4;
            t.rect(x + 1, y + 1, 6, 3, hex("#66625c"));
            t.rect(x + 1, y + 1, 6, 1, hex("#7a766f"));
        }
    t.linha(3 + v, 2, 7 + v, 9, hex("#2f2c29"));  // rachadura
    t.salpicar(r, 8, hex("#4a5440"));
    t.rect(0, 14, 16, 2, hex("#2f2c29"));  // sombra na base
    return t;
}

// ---------- Objetos ----------

void galho(Img& t, std::mt19937& r, float x, float y, float ang, float comp, int esp, int prof) {
    const Cor cor = prof > 2 ? hex("#3a2f28") : hex("#463a31");
    const int passos = static_cast<int>(comp);
    std::uniform_real_distribution<float> torto(-0.35f, 0.35f);
    for (int i = 0; i < passos; ++i) {
        ang += torto(r) * 0.4f;
        x += std::cos(ang);
        y += std::sin(ang);
        for (int e = 0; e < esp; ++e) t.px(static_cast<int>(x) + e, static_cast<int>(y), cor);
    }
    if (prof <= 0) return;
    std::uniform_real_distribution<float> abre(0.35f, 0.75f);
    galho(t, r, x, y, ang - abre(r), comp * 0.62f, std::max(1, esp - 1), prof - 1);
    galho(t, r, x, y, ang + abre(r), comp * 0.6f, std::max(1, esp - 1), prof - 1);
}

Img arvoreMorta(int v) {
    std::mt19937 r(700 + v);
    Img t(32, 48);
    // Raízes
    t.linha(12, 47, 15, 44, hex("#2e2520"));
    t.linha(20, 47, 17, 44, hex("#2e2520"));
    t.linha(9, 46, 14, 45, hex("#2e2520"));
    // Tronco que afina, levemente torto
    for (int y = 47; y >= 22; --y) {
        const float k = (47 - y) / 25.0f;
        const int larg = static_cast<int>(5 - k * 2.5f);
        const int x = 14 + static_cast<int>(std::sin(y * 0.25f + v) * 1.2f);
        t.rect(x, y, larg, 1, hex("#3a2f28"));
        t.px(x, y, hex("#2a221d"));
        if (larg > 2) t.px(x + larg - 1, y, hex("#4d4036"));
    }
    t.px(15, 35, hex("#1e1815"));  // nó
    t.px(16, 35, hex("#1e1815"));
    const float base = -std::numbers::pi_v<float> / 2;
    galho(t, r, 15, 24, base - 0.15f, 10, 2, 3);
    galho(t, r, 16, 29, base + 0.9f + v * 0.1f, 8, 2, 2);
    galho(t, r, 14, 31, base - 0.95f, 7, 1, 2);
    if (v < 2) {
        // Copa cheia e arredondada: tufos do escuro (embaixo) ao claro (em cima, onde bate luz)
        const std::pair<int, int> tufos[] = {{16, 14}, {10, 18}, {22, 18}, {13, 9}, {20, 9}, {16, 5}, {8, 24}, {24, 23}};
        const Cor tons[] = {hex("#1c3a1e"), hex("#264a26"), hex("#315a2e"), hex("#3e6a38")};
        for (int camada = 0; camada < 4; ++camada)
            for (const auto& [x, y] : tufos)
                t.elipse(x - camada / 2, y - camada, 5 - camada, 4 - camada, tons[camada]);
        t.salpicar(r, 30, hex("#4a7a40"), 4, 0, 28, 20);
        t.salpicar(r, 20, hex("#16301a"), 4, 10, 28, 28);
    }
    t.contornar(CONTORNO);
    return t;
}

Img toco() {
    Img t(16, 16);
    t.rect(4, 9, 8, 5, hex("#3a2f28"));
    t.rect(4, 9, 1, 5, hex("#2a221d"));
    t.elipse(8, 9, 4, 2, hex("#6a5844"));
    t.elipse(8, 9, 2, 1, hex("#5a4a3a"));
    t.px(8, 9, hex("#4a3c30"));
    t.linha(3, 14, 5, 13, hex("#2e2520"));
    t.linha(12, 14, 11, 13, hex("#2e2520"));
    t.contornar(CONTORNO);
    return t;
}

Img rocha(int v) {
    std::mt19937 r(800 + v);
    Img t(16, 16);
    if (v == 0) {
        t.elipse(8, 9, 6, 5, hex("#5f5c57"));
        t.elipse(7, 7, 4, 3, hex("#77736c"));
        t.rect(5, 6, 3, 1, hex("#8a867e"));
    } else {
        t.elipse(6, 10, 5, 4, hex("#5f5c57"));
        t.elipse(11, 8, 4, 4, hex("#66625c"));
        t.elipse(10, 7, 2, 2, hex("#7c786f"));
        t.elipse(5, 9, 3, 2, hex("#736f68"));
    }
    t.salpicar(r, 6, hex("#4c4944"));
    t.salpicar(r, 3, hex("#4a5440"));
    t.linha(8, 8, 10, 12, hex("#45423e"));
    t.rect(2, 13, 12, 1, hex("#45423e"));
    t.contornar(CONTORNO);
    return t;
}

Img bau(bool aberto) {
    Img t(16, 16);
    const Cor madeira = hex("#5a3f2a"), escura = hex("#3e2a1c"), ferro = hex("#4a4a52");
    t.rect(2, 7, 12, 7, madeira);
    t.rect(2, 13, 12, 1, escura);
    t.rect(4, 7, 1, 7, ferro);
    t.rect(11, 7, 1, 7, ferro);
    if (aberto) {
        t.rect(3, 4, 10, 3, hex("#1c1410"));  // interior vazio
        t.rect(2, 1, 12, 3, madeira);       // tampa levantada
        t.rect(2, 1, 12, 1, hex("#6a4c34"));
        t.px(6, 6, hex("#8a7438"));          // uma moeda esquecida
    } else {
        t.rect(2, 4, 12, 4, hex("#654832"));
        t.rect(2, 4, 12, 1, hex("#74563c"));
        t.rect(4, 4, 1, 4, ferro);
        t.rect(11, 4, 1, 4, ferro);
        t.rect(7, 7, 2, 2, hex("#b89a48"));  // fechadura
        t.px(7, 7, hex("#e0c470"));
    }
    t.contornar(CONTORNO);
    return t;
}

Img tumulo(int v) {
    Img t(16, 20);
    const int inc = v == 1 ? 1 : 0;
    t.elipse(8, 17, 6, 2, hex("#463b31"));  // montinho de terra
    for (int y = 4; y < 17; ++y) {
        const int desl = inc && y < 10 ? 1 : 0;
        t.rect(4 + desl, y, 8, 1, hex("#6a6863"));
        t.px(4 + desl, y, hex("#7e7c76"));
        t.px(11 + desl, y, hex("#52504c"));
    }
    t.elipse(8 + inc, 5, 4, 2, hex("#6a6863"));
    t.rect(6 + inc, 8, 4, 1, hex("#4c4a46"));  // inscrição gasta
    t.rect(7 + inc, 10, 2, 1, hex("#4c4a46"));
    t.linha(9 + inc, 4, 8 + inc, 9, hex("#4a4844"));  // rachadura
    t.px(5, 15, hex("#4a5440"));
    t.contornar(CONTORNO);
    return t;
}

Img tocha(int q) {
    Img t(8, 20);
    t.rect(3, 9, 2, 11, hex("#4a3828"));
    t.rect(3, 9, 1, 11, hex("#5c4632"));
    t.rect(2, 8, 4, 2, hex("#3c3c42"));  // braseiro
    const int h = 5 + (q == 1 ? 1 : 0);
    const int dx = q == 2 ? 1 : 0;
    t.elipse(4, 8 - h / 2, 2, h / 2, hex("#c8501e"));
    t.elipse(4 + dx, 7 - h / 2, 1, h / 2, hex("#f08a30"));
    t.px(4 + dx, 6, hex("#ffd27a"));
    t.px(4 - dx, 7, hex("#ffd27a"));
    t.px(4 + dx, 1 + q, hex("#a03818"));
    t.contornar(CONTORNO);
    return t;
}

Img cerca(int v) {
    Img t(16, 16);
    const Cor m = hex("#4e4034"), e = hex("#3a2f26");
    t.rect(2, 5, 2, 10, m);
    t.rect(2, 5, 1, 10, e);
    t.rect(12, 7, 2, 8, m);
    if (v == 0) {
        t.rect(2, 7, 12, 2, hex("#5a4a3c"));
        t.linha(4, 11, 9, 13, hex("#5a4a3c"));  // ripa caída
    } else {
        t.linha(3, 8, 10, 6, hex("#5a4a3c"));
        t.rect(9, 12, 5, 1, hex("#5a4a3c"));
    }
    t.contornar(CONTORNO);
    return t;
}

Img arbusto(int v) {
    std::mt19937 r(900 + v);
    Img t(16, 16);
    std::uniform_int_distribution<int> d(-5, 5);
    for (int k = 0; k < 9; ++k) t.linha(8, 14, 8 + d(r), 6 + std::abs(d(r)) / 2, k % 2 ? hex("#5a4c3c") : hex("#4a3f33"));
    t.salpicar(r, 6, hex("#6b6448"));
    return t;
}

Img poco() {
    Img t(24, 24);
    t.elipse(12, 15, 10, 6, hex("#5f5c57"));
    t.elipse(12, 14, 7, 4, hex("#15191d"));
    t.elipse(12, 15, 5, 2, hex("#232f38"));
    for (int a = 0; a < 10; ++a) {  // pedras da borda
        const float ang = a * 0.63f;
        t.px(12 + static_cast<int>(std::cos(ang) * 9), 15 + static_cast<int>(std::sin(ang) * 5), hex("#78746d"));
    }
    t.rect(2, 4, 2, 13, hex("#4a3828"));     // poste esquerdo
    t.rect(20, 7, 2, 10, hex("#4a3828"));    // poste direito (mais baixo: quebrado)
    t.linha(3, 4, 14, 6, hex("#5a4632"));    // travessa caída
    t.rect(2, 22, 20, 1, hex("#3a3733"));
    t.contornar(CONTORNO);
    return t;
}

// ---------- Construções ----------

void tabuasVerticais(Img& t, int x, int y, int w, int h, Cor base, std::mt19937& r) {
    std::uniform_int_distribution<int> tom(-8, 8);
    for (int i = 0; i < w; ++i) {
        const Cor c = clarear(base, ((i / 3) % 2 ? 0.05f : -0.03f) + tom(r) / 200.0f);
        t.rect(x + i, y, 1, h, c);
        if (i % 3 == 0) t.rect(x + i, y, 1, h, clarear(base, -0.22f));
    }
}

void palha(Img& t, int x0, int y0, int w, int h, Cor base, std::mt19937& r, bool buracos) {
    // Telhado de palha em triângulo achatado (frente do telhado)
    for (int y = 0; y < h; ++y) {
        const int recuo = (h - y) * w / (h * 5);
        for (int x = recuo; x < w - recuo; ++x) {
            Cor c = ((x + y * 3) % 5 == 0) ? clarear(base, -0.18f) : base;
            if (y % 4 == 3) c = clarear(base, -0.12f);
            t.px(x0 + x, y0 + y, c);
        }
    }
    std::uniform_int_distribution<int> dx(x0 + 8, x0 + w - 12), dy(y0 + 4, y0 + h - 6);
    if (buracos)
        for (int k = 0; k < 4; ++k) {  // buracos mostrando as vigas
            const int x = dx(r), y = dy(r);
            t.elipse(x, y, 3, 2, hex("#1a1412"));
            t.linha(x - 3, y, x + 3, y - 1, hex("#3a2e24"));
        }
    t.rect(x0, y0 + h - 1, w, 1, clarear(base, -0.3f));
}

Img casa(int nivel) {
    std::mt19937 r(1000 + nivel);
    Img t(64, 88);
    // A base (que colide) ocupa as 48 linhas de baixo: y 40..87
    t.elipse(32, 85, 30, 3, hex("#2a2420", 160));
    if (nivel == 1) {  // Cabana abandonada
        tabuasVerticais(t, 6, 52, 52, 33, hex("#55493e"), r);
        t.rect(14, 60, 1, 6, hex("#2a221d"));  // tábua faltando
        t.rect(40, 54, 2, 10, hex("#1e1815"));
        palha(t, 2, 22, 60, 32, hex("#5c5644"), r, true);
        t.linha(2, 53, 20, 49, hex("#3a2e24"));  // viga caída
        // Porta pendurada torta
        t.rect(27, 66, 10, 19, hex("#120e0c"));
        for (int y = 0; y < 18; ++y) t.rect(28 + y / 6, 67 + y, 7, 1, hex("#4a3c30"));
        // Janela pregada com tábuas em X
        t.rect(44, 62, 9, 8, hex("#141010"));
        t.linha(44, 62, 52, 69, hex("#5a4a3a"));
        t.linha(52, 62, 44, 69, hex("#5a4a3a"));
        // Entulho
        t.rect(6, 82, 8, 2, hex("#4a3c30"));
        t.linha(50, 86, 60, 82, hex("#4a3c30"));
        t.salpicar(r, 40, hex("#4a5440"), 6, 52, 57, 84);  // musgo
    } else if (nivel == 2) {  // Casa reconstruída
        t.rect(6, 80, 52, 6, hex("#5f5c57"));  // alicerce de pedra
        for (int x = 6; x < 58; x += 6) t.rect(x, 80, 1, 6, hex("#45423e"));
        tabuasVerticais(t, 6, 50, 52, 30, hex("#6e5238"), r);
        t.rect(6, 50, 52, 2, hex("#4a3624"));
        palha(t, 2, 20, 60, 32, hex("#8a7a4c"), r, false);
        t.rect(44, 8, 7, 22, hex("#5f5c57"));  // chaminé
        t.rect(44, 8, 7, 2, hex("#77736c"));
        t.rect(27, 64, 10, 21, hex("#5a3e28"));  // porta
        t.rect(27, 64, 10, 1, hex("#3a2a1c"));
        t.rect(29, 70, 6, 1, hex("#45454c"));
        t.px(35, 75, hex("#c9a54a"));
        t.rect(43, 61, 10, 9, hex("#2a3440"));  // janela com vidro
        t.rect(47, 61, 1, 9, hex("#4a3624"));
        t.rect(43, 65, 10, 1, hex("#4a3624"));
        t.rect(41, 61, 2, 9, hex("#5a4030"));  // venezianas
        t.rect(53, 61, 2, 9, hex("#5a4030"));
        t.rect(12, 62, 9, 8, hex("#2a3440"));
        t.rect(16, 62, 1, 8, hex("#4a3624"));
        t.rect(23, 60, 2, 4, hex("#3c3c42"));  // lampião
        t.px(23, 63, hex("#f0b050"));
    } else if (nivel == 3) {  // Mansão medieval
        t.rect(4, 64, 56, 22, hex("#66625c"));  // térreo de pedra
        for (int y = 64; y < 86; y += 4)
            for (int x = 4 + (y / 4 % 2) * 4; x < 60; x += 8) t.rect(x, y, 1, 4, hex("#4c4944"));
        for (int y = 67; y < 86; y += 4) t.rect(4, y, 56, 1, hex("#4c4944"));
        t.rect(4, 42, 56, 22, hex("#c2b8a2"));  // andar de cima em enxaimel
        for (int x = 4; x < 60; x += 9) t.rect(x, 42, 2, 22, hex("#3c2c20"));
        t.linha(6, 62, 13, 44, hex("#3c2c20"));
        t.linha(51, 44, 58, 62, hex("#3c2c20"));
        t.rect(4, 42, 56, 2, hex("#3c2c20"));
        t.rect(4, 62, 56, 2, hex("#3c2c20"));
        for (int y = 0; y < 26; ++y) {  // telhado de ardósia
            const int rec = (26 - y) / 2;
            for (int x = rec; x < 64 - rec; ++x) t.px(x, 16 + y, (x / 3 + y / 3) % 2 ? hex("#4a5262") : hex("#555e70"));
        }
        t.rect(10, 4, 6, 16, hex("#5f5c57"));
        t.rect(48, 6, 6, 14, hex("#5f5c57"));
        t.rect(27, 68, 10, 18, hex("#4a321e"));  // porta em arco
        t.elipse(32, 68, 5, 3, hex("#4a321e"));
        t.px(35, 77, hex("#c9a54a"));
        for (const int x : {10, 44}) {
            t.rect(x, 47, 9, 10, hex("#2a3440"));
            t.rect(x + 4, 47, 1, 10, hex("#3c2c20"));
            t.rect(x - 1, 57, 11, 2, hex("#4a3624"));  // floreira
            t.px(x + 1, 56, hex("#9a4a5a"));
            t.px(x + 6, 56, hex("#b0a050"));
        }
    } else {  // Residência encantada
        const Cor branca = hex("#d6cfc0"), sombra = hex("#a8a092"), ouro = hex("#d8b048");
        t.rect(4, 50, 50, 36, branca);
        for (int y = 54; y < 86; y += 6) t.rect(4, y, 50, 1, sombra);
        t.rect(4, 50, 50, 2, ouro);
        for (int y = 0; y < 30; ++y) {  // telhado azul
            const int rec = (30 - y) / 2;
            for (int x = rec; x < 58 - rec; ++x) t.px(x, 22 + y, (x / 3 + y / 2) % 2 ? hex("#34508a") : hex("#3c5a9a"));
        }
        t.rect(2, 51, 54, 1, ouro);
        // Torre com cone à direita
        t.rect(48, 26, 14, 60, branca);
        t.rect(48, 26, 2, 60, sombra);
        for (int y = 0; y < 22; ++y) {
            const int meia = y / 3;
            t.rect(55 - meia, 4 + y, meia * 2 + 1, 1, y % 3 ? hex("#34508a") : hex("#2c4478"));
        }
        t.rect(48, 26, 14, 1, ouro);
        t.elipse(55, 2, 2, 3, hex("#8fe0ff"));  // cristal no topo
        t.px(55, 1, hex("#ffffff"));
        // Janelas que brilham
        for (const int x : {10, 34}) {
            t.rect(x, 58, 8, 12, hex("#8fd0ff"));
            t.elipse(x + 4, 58, 4, 2, hex("#8fd0ff"));
            t.rect(x + 3, 56, 1, 14, ouro);
        }
        t.rect(53, 40, 5, 8, hex("#8fd0ff"));
        t.rect(22, 66, 10, 20, hex("#3a5a9a"));  // porta azul com arco dourado
        t.elipse(27, 66, 5, 3, hex("#3a5a9a"));
        t.rect(22, 64, 10, 1, ouro);
        t.px(30, 76, ouro);
    }
    t.contornar(CONTORNO);
    return t;
}

Img casteloRuina() {
    std::mt19937 r(2000);
    Img t(160, 112);
    const Cor pedra = hex("#5c5954"), clara = hex("#706c66"), escura = hex("#403d3a");
    auto blocos = [&](int x, int y, int w, int h) {
        t.rect(x, y, w, h, pedra);
        for (int j = y; j < y + h; j += 5) {
            t.rect(x, j, w, 1, escura);
            for (int i = x + ((j / 5) % 2) * 4; i < x + w; i += 8) t.rect(i, j, 1, 5, escura);
        }
        t.rect(x, y, w, 2, clara);
    };
    // Muralha de fundo com ameias quebradas
    blocos(16, 34, 128, 60);
    std::uniform_int_distribution<int> quebra(0, 3);
    for (int x = 16; x < 144; x += 8)
        if (quebra(r) > 0) blocos(x, 28 + quebra(r) * 2, 5, 6);
    // Torres
    blocos(2, 12, 30, 84);
    blocos(130, 30, 28, 66);  // torre direita desabada (mais baixa)
    for (int x = 2; x < 32; x += 7) blocos(x, 6, 4, 6);
    for (int k = 0; k < 18; ++k) t.px(130 + k * 3 / 2, 30 - (k % 4), TRANSP);
    // Janelas escuras
    for (const auto& [x, y] : {std::pair{12, 30}, {12, 56}, {140, 50}, {50, 50}, {104, 50}}) {
        t.rect(x, y, 6, 10, hex("#110d0c"));
        t.elipse(x + 3, y, 3, 2, hex("#110d0c"));
    }
    // Portão em arco desabado
    t.rect(66, 60, 28, 36, hex("#0e0b0a"));
    t.elipse(80, 60, 14, 9, hex("#0e0b0a"));
    t.linha(66, 70, 94, 88, hex("#4a3828"));  // ponte levadiça caída
    t.linha(66, 72, 94, 90, hex("#3a2c20"));
    // Rachaduras, fuligem e musgo
    for (int k = 0; k < 7; ++k) {
        std::uniform_int_distribution<int> px(20, 140), py(36, 90);
        const int x = px(r), y = py(r);
        t.linha(x, y, x + 3, y + 8, hex("#2e2b28"));
    }
    t.salpicar(r, 160, hex("#4a5440"), 0, 30, 159, 95);
    t.salpicar(r, 90, hex("#33302d"), 0, 10, 159, 95);
    // Entulho na frente
    for (int k = 0; k < 14; ++k) {
        std::uniform_int_distribution<int> px(4, 150), py(96, 108);
        const int x = px(r), y = py(r);
        t.elipse(x, y, 3 + k % 3, 2, k % 2 ? pedra : clara);
    }
    t.contornar(CONTORNO);
    return t;
}

// ---------- Herói ----------

struct Visu {
    Cor pele = hex("#d2a27e"), cabelo = hex("#2e2622"), tunica = hex("#4e5260"), capa = hex("#6a2a2a"), capaE = hex("#4a1c1c"),
        calca = hex("#3c3a44"), bota = hex("#2a2220"), cinto = hex("#3a2a1e"), ouro = hex("#b8963e"), olho = hex("#1a1414");
};

}  // namespace

void machadoFerramenta(Img& t, int x0, int y0, int x1, int y1) {
    t.linha(x0, y0, x1, y1, hex("#6a4a2a"));
    t.rect(x1 - 1, y1 - 1, 3, 3, hex("#8a8a92"));
    t.px(x1 + 1, y1 - 1, hex("#b0b0b8"));
}

namespace {

void espada(Img& t, int x0, int y0, int x1, int y1) {
    t.linha(x0, y0, x1, y1, hex("#c8ccd8"));
    t.px(x1, y1, hex("#ffffff"));
    t.rect(x0 - 1, y0 - 1, 3, 3, hex("#8a6a2a"));  // guarda dourada
}

// dir: 0 baixo, 1 cima, 2 lado (virado para a direita); quadro 0..3 (andar) ou 4..5 (golpe)
Img heroi(int dir, int q, bool comEspada = false) {
    void (*machado)(Img&, int, int, int, int) = comEspada ? espada : gen::machadoFerramenta;
    const Visu c;
    Img t(16, 24);
    const bool golpe = q >= 4;
    const int passo = golpe ? 0 : (q == 1 ? 1 : q == 3 ? -1 : 0);
    const int sobe = (q == 1 || q == 3) ? 1 : 0;  // corpo sobe 1 px a cada passo
    const int y0 = -sobe;

    t.elipse(8, 22, 5, 1, hex("#000000", 70));  // sombra
    if (dir == 2) {
        // Pernas em passada
        t.rect(6 + passo, 17 + y0, 2, 4, c.calca);
        t.rect(8 - passo, 17 + y0, 2, 4, clarear(c.calca, -0.15f));
        t.rect(6 + passo, 21, 3, 2, c.bota);
        t.rect(8 - passo, 21, 3, 2, clarear(c.bota, -0.2f));
        t.rect(3, 9 + y0, 4, 10, c.capa);  // capa atrás
        t.rect(3, 9 + y0, 1, 10, c.capaE);
        t.rect(5, 10 + y0, 6, 8, c.tunica);
        t.rect(5, 15 + y0, 6, 1, c.cinto);
        t.rect(5, 2 + y0, 6, 7, c.pele);   // cabeça de perfil
        t.rect(4, 2 + y0, 4, 5, c.cabelo);
        t.rect(5, 1 + y0, 6, 2, c.cabelo);
        t.rect(5, 3 + y0, 6, 1, c.ouro);   // diadema
        t.px(10, 5 + y0, c.olho);
        if (golpe) {
            if (q == 4) { t.rect(7, 6 + y0, 2, 4, c.tunica); machado(t, 8, 7 + y0, 5, 1 + y0); }
            else { t.rect(9, 11 + y0, 4, 2, c.tunica); machado(t, 12, 12 + y0, 15, 15 + y0); }
        } else {
            t.rect(7 - passo, 11 + y0, 2, 5, clarear(c.tunica, -0.12f));  // braço balançando
            t.px(7 - passo, 16 + y0, c.pele);
        }
    } else if (dir == 0) {
        t.rect(5, 17 + y0, 2, 4 - (passo > 0), c.calca);
        t.rect(9, 17 + y0, 2, 4 - (passo < 0), c.calca);
        t.rect(5, 21 - (passo > 0), 3, 2, c.bota);
        t.rect(8, 21 - (passo < 0), 3, 2, c.bota);
        t.rect(3, 9 + y0, 10, 10, c.capaE);  // capa aparecendo dos lados
        t.rect(4, 10 + y0, 8, 8, c.tunica);
        t.rect(7, 10 + y0, 2, 5, clarear(c.tunica, 0.08f));
        t.rect(4, 15 + y0, 8, 1, c.cinto);
        t.px(8, 15 + y0, c.ouro);
        t.rect(4, 9 + y0, 8, 2, c.capa);  // gola da capa
        t.rect(5, 2 + y0, 6, 7, c.pele);
        t.rect(4, 1 + y0, 8, 3, c.cabelo);
        t.rect(4, 4 + y0, 1, 4, c.cabelo);
        t.rect(11, 4 + y0, 1, 4, c.cabelo);
        t.rect(5, 3 + y0, 6, 1, c.ouro);
        t.px(8, 3 + y0, hex("#9a2a2a"));  // pedra do diadema
        t.px(6, 6 + y0, c.olho);
        t.px(9, 6 + y0, c.olho);
        if (golpe) {
            if (q == 4) machado(t, 12, 9 + y0, 13, 2 + y0);
            else machado(t, 11, 14 + y0, 12, 21);
        } else {
            t.rect(3, 11 + y0 + (passo > 0), 1, 5, c.tunica);
            t.rect(12, 11 + y0 + (passo < 0), 1, 5, c.tunica);
        }
    } else {  // costas
        t.rect(5, 17 + y0, 2, 4 - (passo < 0), c.calca);
        t.rect(9, 17 + y0, 2, 4 - (passo > 0), c.calca);
        t.rect(5, 21 - (passo < 0), 3, 2, c.bota);
        t.rect(8, 21 - (passo > 0), 3, 2, c.bota);
        if (golpe) {
            if (q == 4) machado(t, 12, 10 + y0, 12, 1 + y0);
            else machado(t, 11, 8 + y0, 9, 0);
        }
        t.rect(3, 9 + y0, 10, 11, c.capa);  // capa cobrindo as costas
        t.rect(3, 9 + y0, 1, 11, c.capaE);
        t.rect(8, 11 + y0, 1, 8, c.capaE);
        t.rect(5, 2 + y0, 6, 7, c.cabelo);
        t.rect(4, 1 + y0, 8, 6, c.cabelo);
        t.rect(4, 3 + y0, 8, 1, c.ouro);
    }
    t.contornar(CONTORNO);
    return t;
}

// ---------- Moradores (lidos de Data/NPCs/npcs.json) ----------

struct AparenciaNpc {
    Cor pele, cabelo, roupa, roupa2;
    bool barba = false, avental = false, saia = false, capuz = false, elmo = false, chapeu = false;
};

// dir: 0 baixo, 1 cima, 2 lado (direita); quadro 0..3
Img morador(const AparenciaNpc& a, int dir, int q) {
    Img t(16, 24);
    const int passo = q == 1 ? 1 : q == 3 ? -1 : 0;
    const int y0 = (q == 1 || q == 3) ? -1 : 0;
    const Cor roupaE = clarear(a.roupa, -0.25f), roupaC = clarear(a.roupa, 0.15f), bota = hex("#2a2220"), olho = hex("#1a1414");
    const Cor cabeloE = clarear(a.cabelo, -0.25f), peleE = clarear(a.pele, -0.18f);
    t.elipse(8, 22, 5, 1, hex("#000000", 70));
    // Pernas (a saia esconde)
    if (a.saia) {
        t.rect(4, 16 + y0, 8, 5, roupaE);
        t.rect(4, 16 + y0, 2, 5, clarear(roupaE, -0.15f));
        t.rect(5 + passo, 21, 2, 2, bota);
        t.rect(9 - passo, 21, 2, 2, bota);
    } else if (dir == 2) {
        t.rect(6 + passo, 17 + y0, 2, 4, hex("#3c3a44"));
        t.rect(8 - passo, 17 + y0, 2, 4, hex("#2e2c36"));
        t.rect(6 + passo, 21, 3, 2, bota);
        t.rect(8 - passo, 21, 3, 2, clarear(bota, -0.2f));
    } else {
        t.rect(5, 17 + y0, 2, 4 - (passo > 0), hex("#3c3a44"));
        t.rect(9, 17 + y0, 2, 4 - (passo < 0), hex("#3c3a44"));
        t.rect(5, 21 - (passo > 0), 3, 2, bota);
        t.rect(8, 21 - (passo < 0), 3, 2, bota);
    }
    // Tronco com luz do lado esquerdo e sombra do direito
    const int tx = dir == 2 ? 5 : 4, tw = dir == 2 ? 6 : 8;
    t.rect(tx, 10 + y0, tw, 7, a.roupa);
    t.rect(tx, 10 + y0, 1, 7, roupaC);
    t.rect(tx + tw - 1, 10 + y0, 1, 7, roupaE);
    t.rect(tx, 15 + y0, tw, 1, a.roupa2);  // cinto/faixa
    if (a.avental && dir != 1) t.rect(tx + 1, 12 + y0, tw - 2, 5, hex("#6a5440"));
    // Braços
    if (dir == 2) {
        t.rect(7 - passo, 11 + y0, 2, 5, roupaE);
        t.px(7 - passo, 16 + y0, a.pele);
    } else {
        t.rect(3, 11 + y0 + (passo > 0), 1, 5, roupaE);
        t.rect(12, 11 + y0 + (passo < 0), 1, 5, roupaE);
        t.px(3, 16 + y0 + (passo > 0), peleE);
        t.px(12, 16 + y0 + (passo < 0), peleE);
    }
    // Cabeça
    if (dir == 1) {
        t.rect(5, 3 + y0, 6, 7, a.cabelo);
        t.rect(5, 3 + y0, 6, 1, clarear(a.cabelo, 0.15f));
        t.rect(10, 4 + y0, 1, 6, cabeloE);
    } else {
        const int hx = dir == 2 ? 6 : 5;
        t.rect(hx, 3 + y0, dir == 2 ? 5 : 6, 7, a.pele);
        t.rect(hx, 8 + y0, dir == 2 ? 5 : 6, 1, peleE);
        t.rect(hx, 2 + y0, dir == 2 ? 5 : 6, 2, a.cabelo);
        if (dir == 2) {
            t.rect(5, 2 + y0, 3, 5, a.cabelo);
            t.px(10, 5 + y0, olho);
        } else {
            t.rect(4, 3 + y0, 1, 4, a.cabelo);
            t.rect(11, 3 + y0, 1, 4, cabeloE);
            t.px(6, 6 + y0, olho);
            t.px(9, 6 + y0, olho);
        }
        if (a.barba) t.rect(hx + (dir == 2 ? 1 : 0), 8 + y0, dir == 2 ? 4 : 6, 3, a.cabelo);
    }
    // Cobertura da cabeça
    if (a.capuz) {
        t.rect(4, 1 + y0, 8, 3, a.roupa);
        t.rect(4, 1 + y0, 1, 8, a.roupa);
        t.rect(11, 1 + y0, 1, 8, roupaE);
        if (dir == 1) t.rect(4, 1 + y0, 8, 9, a.roupa);
    }
    if (a.elmo) {
        t.rect(4, 1 + y0, 8, 3, hex("#7a7a84"));
        t.rect(4, 1 + y0, 8, 1, hex("#a0a0aa"));
        t.rect(7, 0 + y0, 2, 1, a.roupa2);  // pluma
    }
    if (a.chapeu) {
        t.rect(3, 2 + y0, 10, 1, hex("#8a7448"));
        t.rect(5, 0 + y0, 6, 2, hex("#9a8454"));
    }
    t.contornar(CONTORNO);
    return t;
}

void moradores(Lista& l) {
    std::ifstream f("Data/NPCs/npcs.json");
    if (!f) {
        std::fprintf(stderr, "aviso: Data/NPCs/npcs.json não encontrado (rode a partir da raiz do projeto)\n");
        return;
    }
    const auto j = nlohmann::json::parse(f, nullptr, false);
    if (j.is_discarded()) return;
    const char* dirs[] = {"baixo", "cima", "lado"};
    for (const auto& n : j["npcs"]) {
        const auto& ap = n["aparencia"];
        AparenciaNpc a{hex(ap.value("pele", "#d0a080").c_str()), hex(ap.value("cabelo", "#3a2a20").c_str()),
                       hex(ap.value("roupa", "#5a5050").c_str()), hex(ap.value("roupa2", "#3a3030").c_str())};
        a.barba = ap.value("barba", false);
        a.avental = ap.value("avental", false);
        a.saia = ap.value("saia", false);
        a.capuz = ap.value("capuz", false);
        a.elmo = ap.value("elmo", false);
        a.chapeu = ap.value("chapeu", false);
        const std::string id = n["id"].get<std::string>();
        for (int d = 0; d < 3; ++d)
            for (int q = 0; q < 4; ++q) l.emplace_back(std::format("npc_{}_{}_{}", id, dirs[d], q), morador(a, d, q));
    }
}

Img barraco() {
    std::mt19937 r(3000);
    Img t(48, 44);
    t.elipse(24, 42, 22, 2, hex("#000000", 90));
    // Paredes de tábuas escuras remendadas
    tabuasVerticais(t, 4, 24, 40, 18, hex("#3e3328"), r);
    t.rect(4, 40, 40, 2, hex("#2a221c"));
    // Telhado de tábuas tortas, com lona remendada
    for (int y = 0; y < 16; ++y) {
        const int rec = (16 - y) / 2;
        for (int x = rec; x < 48 - rec; ++x) t.px(x, 10 + y, ((x + y / 3) % 6 == 0) ? hex("#2e2620") : hex("#4a3c30"));
    }
    t.rect(26, 12, 12, 8, hex("#5a5444"));  // lona
    t.rect(26, 12, 12, 1, hex("#6a6450"));
    t.linha(2, 26, 46, 24, hex("#2a221c"));
    // Porta (pano pendurado) e janelinha
    t.rect(20, 30, 8, 12, hex("#120e0c"));
    t.rect(20, 30, 8, 3, hex("#5a3a2a"));
    t.rect(34, 30, 5, 4, hex("#1a1612"));
    t.salpicar(r, 30, hex("#3a5230"), 4, 10, 43, 41);  // musgo
    // Lenha empilhada ao lado
    for (int i = 0; i < 3; ++i) t.elipse(7 + i * 3, 39 - (i % 2) * 2, 2, 2, hex("#5a4632"));
    t.contornar(CONTORNO);
    return t;
}

Img fogueira(int q) {
    Img t(16, 20);
    t.elipse(8, 17, 6, 2, hex("#2a2420"));
    for (int i = 0; i < 6; ++i) t.px(3 + i * 2, 17 + (i % 2), hex("#6a6460"));  // pedras em volta
    t.linha(3, 17, 12, 14, hex("#4a3420"));  // lenha cruzada
    t.linha(4, 14, 13, 17, hex("#3a2a1a"));
    const int alt = 7 + (q % 2) * 2;
    const int dx = q == 1 ? 1 : q == 3 ? -1 : 0;
    t.elipse(8, 15 - alt / 2, 4, alt / 2, hex("#c04a1c"));
    t.elipse(8 + dx, 14 - alt / 2, 3, alt / 2 - 1, hex("#f0882c"));
    t.elipse(8 - dx, 14 - alt / 3, 1, alt / 3, hex("#ffd27a"));
    t.px(8 + dx * 2, 15 - alt, hex("#e06020"));
    t.contornar(CONTORNO);
    return t;
}

Img coracao(bool cheio) {
    Img t(7, 6);
    const Cor c = cheio ? hex("#d84a5a") : hex("#3a2a2e");
    t.rect(1, 0, 2, 1, c);
    t.rect(4, 0, 2, 1, c);
    t.rect(0, 1, 7, 2, c);
    t.rect(1, 3, 5, 1, c);
    t.rect(2, 4, 3, 1, c);
    t.px(3, 5, c);
    if (cheio) t.px(1, 1, hex("#f0a0a8"));
    return t;
}

// ---------- Construções da fase 5 (3 níveis: madeira podre → enxaimel → pedra) ----------

// Parede frontal: retângulo [x, y, w, h]
void parede(Img& t, int x, int y, int w, int h, int nivel, std::mt19937& r) {
    if (nivel == 1) {
        tabuasVerticais(t, x, y, w, h, hex("#3e3328"), r);
        t.salpicar(r, w * h / 18, hex("#33452c"), x, y, x + w - 1, y + h - 1);  // musgo
    } else if (nivel == 2) {
        t.rect(x, y + h - 5, w, 5, hex("#5f5c57"));  // alicerce de pedra
        for (int i = x; i < x + w; i += 5) t.rect(i, y + h - 5, 1, 5, hex("#45423e"));
        t.rect(x, y, w, h - 5, hex("#b4a88e"));  // reboco
        for (int i = x; i < x + w; i += 8) t.rect(i, y, 2, h - 5, hex("#3c2c20"));  // vigas
        t.rect(x, y, w, 2, hex("#3c2c20"));
        t.salpicar(r, w * h / 30, hex("#9a8e76"), x, y, x + w - 1, y + h - 6);
    } else {
        t.rect(x, y, w, h, hex("#6a665f"));
        for (int j = y; j < y + h; j += 4) {
            t.rect(x, j, w, 1, hex("#4c4944"));
            for (int i = x + ((j / 4) % 2) * 3; i < x + w; i += 7) t.rect(i, j, 1, 4, hex("#4c4944"));
        }
        t.rect(x, y, w, 1, hex("#85817a"));
    }
}

// Telhado em trapézio sobre a parede; nível 3 usa a cor dada
void telhado(Img& t, int x, int y, int w, int h, int nivel, Cor corN3, std::mt19937& r) {
    const Cor base = nivel == 1 ? hex("#4a3c30") : nivel == 2 ? hex("#7a4a32") : corN3;
    for (int j = 0; j < h; ++j) {
        const int rec = (h - j) * w / (h * 5);
        for (int i = rec; i < w - rec; ++i) {
            Cor c = ((i / 3 + j / 2) % 2) ? base : clarear(base, -0.12f);
            if (j % 4 == 3) c = clarear(base, -0.22f);
            if (j < 2) c = clarear(base, 0.12f);
            t.px(x + i, y + j, c);
        }
    }
    t.rect(x, y + h - 1, w, 1, clarear(base, -0.35f));
    if (nivel == 1) {  // buracos e tábuas soltas
        std::uniform_int_distribution<int> dx(x + 6, x + w - 8), dy(y + 3, y + h - 4);
        for (int k = 0; k < 2 + w / 30; ++k) {
            const int px = dx(r), py = dy(r);
            t.elipse(px, py, 2, 1, hex("#16110f"));
        }
    }
}

void porta(Img& t, int cx, int yBase, int nivel) {
    const int w = 8, h = nivel == 3 ? 13 : 11;
    t.rect(cx - w / 2, yBase - h, w, h, nivel == 1 ? hex("#1a1412") : hex("#4a321e"));
    if (nivel > 1) {
        t.rect(cx - w / 2, yBase - h, w, 1, hex("#2e2014"));
        t.px(cx + 2, yBase - h / 2, hex("#c9a54a"));
    }
    if (nivel == 3) t.elipse(cx, yBase - h, w / 2, 2, hex("#4a321e"));
}

void janela(Img& t, int x, int y, int nivel) {
    if (nivel == 1) {
        t.rect(x, y, 6, 5, hex("#141010"));
        t.linha(x, y, x + 5, y + 4, hex("#5a4a3a"));
        return;
    }
    t.rect(x, y, 6, 6, hex("#2a3440"));
    t.rect(x + 2, y, 1, 6, hex("#3c2c20"));
    t.rect(x, y + 2, 6, 1, hex("#3c2c20"));
    if (nivel == 3) t.rect(x - 1, y + 6, 8, 1, hex("#85817a"));
}

// Casa genérica (moradia, taverna, forja, base do posto): parede + telhado + porta + janelas
Img predio(int W, int H, int alturaParede, int nivel, Cor telhadoN3, uint32_t semente, int janelas = 2) {
    std::mt19937 r(semente);
    Img t(W, H);
    t.elipse(W / 2, H - 2, W / 2 - 1, 2, hex("#000000", 90));
    const int yParede = H - alturaParede - 2;
    parede(t, 2, yParede, W - 4, alturaParede, nivel, r);
    telhado(t, 0, 2, W, yParede - 1, nivel, telhadoN3, r);
    porta(t, W / 2, H - 2, nivel);
    for (int i = 0; i < janelas; ++i) {
        const int x = i == 0 ? 7 : W - 13;
        janela(t, x, yParede + 4, nivel);
    }
    return t;
}

Img moradia(int n) {
    Img t = predio(48, 60, 20, n, hex("#8a3a2e"), 5000 + n);
    if (n >= 2) t.rect(36, 6, 5, 12, hex("#5f5c57"));  // chaminé
    t.contornar(CONTORNO);
    return t;
}

Img taverna(int n) {
    Img t = predio(80, 88, n == 3 ? 34 : 26, n, hex("#3a5a7a"), 5100 + n, 2);
    // Placa com caneca pendurada
    t.linha(60, 50, 70, 50, hex("#3a2a1a"));
    t.rect(64, 51, 10, 9, hex("#6a4a2a"));
    t.rect(66, 53, 5, 5, hex("#d8b048"));
    t.rect(71, 54, 1, 3, hex("#d8b048"));
    t.rect(66, 53, 5, 1, hex("#f0f0e0"));  // espuma
    // Barris na frente
    for (int i = 0; i < (n == 1 ? 1 : 2); ++i) {
        t.elipse(8 + i * 8, 82, 3, 4, hex("#5a3a22"));
        t.rect(5 + i * 8, 80, 7, 1, hex("#3c3c42"));
    }
    if (n >= 2) t.rect(10, 4, 6, 18, hex("#5f5c57"));
    if (n == 3) {  // sacada
        t.rect(14, 46, 52, 2, hex("#3c2c20"));
        for (int x = 14; x < 66; x += 4) t.rect(x, 42, 1, 4, hex("#3c2c20"));
    }
    t.contornar(CONTORNO);
    return t;
}

Img mercado(int n) {
    std::mt19937 r(5200 + n);
    Img t(80, 72);
    t.elipse(40, 70, 38, 2, hex("#000000", 90));
    const Cor listra1[] = {hex("#8a3a32"), hex("#2e5a8a"), hex("#6a2a7a")};
    const Cor listra2[] = {hex("#c8b890"), hex("#d8d0b8"), hex("#e0b848")};
    const int barracas = n == 1 ? 2 : 3;
    for (int b = 0; b < barracas; ++b) {
        const int x = 4 + b * (n == 1 ? 38 : 25), w = n == 1 ? 34 : 23;
        // Balcão com mercadoria
        t.rect(x, 46, w, 20, hex(n == 3 ? "#6a4a2a" : "#4a3828"));
        t.rect(x, 46, w, 2, hex("#7a5a38"));
        for (int i = 0; i < w - 4; i += 4) t.elipse(x + 3 + i, 44, 2, 2, b % 2 ? hex("#b04a2a") : hex("#c8a040"));
        // Postes e toldo listrado
        t.rect(x, 24, 2, 42, hex("#3a2a1a"));
        t.rect(x + w - 2, 24, 2, 42, hex("#3a2a1a"));
        for (int j = 0; j < 12; ++j)
            for (int i = -2; i < w + 2; ++i) t.px(x + i, 18 + j, ((i + 2) / 4) % 2 ? listra1[n - 1] : listra2[n - 1]);
        if (n == 1) t.salpicar(r, 20, hex("#3a2a20"), x - 2, 18, x + w + 1, 29);  // toldo remendado
        for (int i = -2; i < w + 2; i += 4) t.px(x + i, 30, listra1[n - 1]);
    }
    // Caixotes
    t.rect(70, 58, 8, 8, hex("#6a4e30"));
    t.linha(70, 58, 77, 65, hex("#4a3420"));
    t.contornar(CONTORNO);
    return t;
}

Img capela(int n) {
    std::mt19937 r(5300 + n);
    Img t(64, 100);
    t.elipse(32, 98, 30, 2, hex("#000000", 90));
    parede(t, 6, 66, 52, 32, n, r);
    telhado(t, 2, 50, 60, 17, n, hex("#4a5568"), r);
    // Campanário
    const int tw = n == 3 ? 16 : 12, tx = 32 - tw / 2;
    parede(t, tx, 26, tw, 26, n, r);
    for (int j = 0; j < 22; ++j) {
        const int meia = j * tw / 44 + 1;
        t.rect(32 - meia, 4 + j, meia * 2, 1, n == 1 ? hex("#4a3c30") : n == 2 ? hex("#7a4a32") : hex("#3a4a6a"));
    }
    t.rect(30, 34, 4, 5, hex("#16110f"));
    t.elipse(32, 36, 2, 2, hex(n == 1 ? "#5a4a2a" : "#c9a54a"));  // sino
    // Rosácea
    if (n >= 2) {
        t.elipse(32, 76, 5, 5, hex("#2a3440"));
        if (n == 3) {
            t.elipse(32, 76, 4, 4, hex("#8a3a6a"));
            t.elipse(32, 76, 2, 2, hex("#3a6aaa"));
            t.px(32, 76, hex("#e0c050"));
        }
    }
    porta(t, 32, 98, n);
    if (n == 3) {  // torres laterais da catedral
        for (const int x : {6, 50}) {
            parede(t, x, 46, 8, 22, n, r);
            for (int j = 0; j < 12; ++j) t.rect(x + 4 - j / 3, 34 + j, (j / 3) * 2 + 1, 1, hex("#3a4a6a"));
        }
    }
    t.contornar(CONTORNO);
    return t;
}

Img forja(int n) {
    Img t = predio(64, 84, 26, n, hex("#4a3a3a"), 5400 + n, 1);
    // Chaminé larga com brasa
    t.rect(44, 4, 10, 30, hex("#4c4944"));
    t.rect(44, 4, 10, 2, hex("#6a665f"));
    t.rect(46, 2, 6, 3, hex(n == 3 ? "#f08a30" : "#a04a20"));
    // Abertura da forja com fogo
    t.rect(10, 62, 14, 12, hex("#1a1412"));
    t.elipse(17, 70, 5, 3, hex("#c04a1c"));
    t.elipse(17, 70, 3, 2, hex("#f0a040"));
    // Bigorna na frente
    t.rect(40, 76, 12, 3, hex("#3c3c44"));
    t.rect(43, 79, 6, 4, hex("#2c2c34"));
    t.rect(38, 76, 3, 2, hex("#3c3c44"));
    t.contornar(CONTORNO);
    return t;
}

Img posto(int n) {
    std::mt19937 r(5500 + n);
    Img t(48, 84);
    t.elipse(24, 82, 22, 2, hex("#000000", 90));
    if (n == 1) {
        // Paliçada e plataforma de vigia de madeira
        for (int x = 2; x < 46; x += 4) {
            t.rect(x, 56, 3, 26, hex("#4a3a2a"));
            t.px(x + 1, 55, hex("#4a3a2a"));
        }
        t.rect(16, 18, 2, 40, hex("#3a2a1a"));
        t.rect(30, 18, 2, 40, hex("#3a2a1a"));
        t.rect(12, 16, 24, 4, hex("#5a4632"));
        t.linha(16, 30, 31, 44, hex("#3a2a1a"));
        t.linha(31, 30, 16, 44, hex("#3a2a1a"));
        t.rect(14, 8, 20, 8, hex("#4a3c30"));
    } else {
        parede(t, 2, 40, 44, 42, n, r);
        for (int x = 2; x < 46; x += 6) parede(t, x, 34, 4, 6, n, r);  // ameias
        porta(t, 24, 82, n);
        janela(t, 8, 50, n);
        janela(t, 34, 50, n);
        // Estandarte
        t.rect(22, 14, 1, 22, hex("#3a2a1a"));
        t.rect(23, 14, 10, 8, hex(n == 3 ? "#d04a3a" : "#8a2a2a"));
        if (n == 3) t.px(27, 17, hex("#e0c050"));
    }
    t.contornar(CONTORNO);
    return t;
}

Img torre(int n) {
    std::mt19937 r(5600 + n);
    Img t(32, 96);
    t.elipse(16, 94, 14, 2, hex("#000000", 90));
    if (n == 1) {
        for (const int x : {5, 25}) t.rect(x, 20, 2, 74, hex("#3a2a1a"));
        for (int y = 30; y < 92; y += 16) {
            t.linha(5, y, 26, y + 14, hex("#4a3a2a"));
            t.linha(26, y, 5, y + 14, hex("#4a3a2a"));
        }
        t.rect(2, 16, 28, 5, hex("#5a4632"));
        t.rect(4, 6, 24, 10, hex("#4a3c30"));
    } else {
        parede(t, 5, 22, 22, 72, n, r);
        for (int x = 3; x < 29; x += 6) parede(t, x, 16, 4, 6, n, r);
        janela(t, 13, 40, n);
        janela(t, 13, 62, n);
        porta(t, 16, 94, n);
        if (n == 3) {  // cristal arcano flutuando e runas
            t.elipse(16, 6, 3, 5, hex("#6ad0ff"));
            t.elipse(16, 5, 1, 3, hex("#e0f8ff"));
            for (int y = 30; y < 90; y += 12) t.px(8, y, hex("#6ad0ff"));
        }
    }
    t.contornar(CONTORNO);
    return t;
}

Img campo(int n) {
    std::mt19937 r(5700 + n);
    Img t(64, 52);
    t.rect(1, 6, 62, 44, hex("#3a2c22"));  // terra arada
    const Cor broto = n == 1 ? hex("#4a6a34") : n == 2 ? hex("#6a8a3a") : hex("#c8a840");
    for (int fila = 0; fila < 6; ++fila) {
        const int y = 10 + fila * 7;
        t.rect(2, y + 3, 60, 1, hex("#2a2018"));
        for (int x = 4; x < 60; x += (n == 1 ? 6 : 3)) {
            if (n == 1 && r() % 3 == 0) continue;
            t.rect(x, y - (n == 3 ? 3 : 1), 1, n == 3 ? 4 : 2, broto);
            if (n == 3) t.px(x, y - 4, hex("#e0c860"));
        }
    }
    // Cerca
    const Cor cerca = hex(n == 1 ? "#4a3a2a" : "#6a5038");
    for (int x = 0; x < 64; x += 8) t.rect(x, 2, 2, 8, cerca);
    if (n >= 2) t.rect(0, 4, 64, 1, cerca);
    if (n == 1) t.linha(20, 4, 34, 7, cerca);
    if (n == 3) {  // espantalho
        t.rect(52, 20, 1, 22, hex("#4a3a2a"));
        t.rect(47, 26, 11, 1, hex("#4a3a2a"));
        t.elipse(52, 19, 3, 3, hex("#c8a860"));
        t.rect(49, 15, 7, 2, hex("#5a4a30"));
    }
    t.contornar(CONTORNO);
    return t;
}

// Canteiro de obras: fundação, andaimes e tábuas empilhadas
Img obra(int wTiles, int hTiles) {
    const int W = wTiles * 16, H = hTiles * 16 + 24;
    std::mt19937 r(5800 + wTiles * 10 + hTiles);
    Img t(W, H);
    t.rect(1, H - hTiles * 16 + 4, W - 2, hTiles * 16 - 6, hex("#4a3e32"));
    t.salpicar(r, W * hTiles, hex("#3a3026"), 1, H - hTiles * 16 + 4, W - 2, H - 3);
    // Fundação de pedra
    for (int x = 2; x < W - 2; x += 6) t.rect(x, H - 8, 5, 4, hex("#6a665f"));
    // Andaimes
    for (int x = 3; x < W - 2; x += std::max(10, W / 4)) t.rect(x, 6, 2, H - 10, hex("#6a5038"));
    for (int y = 10; y < H - 8; y += 12) t.rect(2, y, W - 4, 2, hex("#7a5e40"));
    t.linha(3, H - 10, W - 4, 10, hex("#5a4430"));
    // Tábuas empilhadas e balde
    for (int i = 0; i < 3; ++i) t.rect(W - 18, H - 6 - i * 2, 14, 2, hex(i % 2 ? "#8a6a48" : "#7a5a3a"));
    t.contornar(CONTORNO);
    return t;
}

Img iconeComida() {
    Img t(10, 10);
    t.elipse(5, 5, 4, 3, hex("#a8743a"));
    t.elipse(5, 4, 3, 2, hex("#c8944a"));
    t.px(3, 3, hex("#e8c070"));
    t.linha(3, 6, 7, 6, hex("#7a5028"));
    t.contornar(CONTORNO);
    return t;
}

void construcoesFase5(Lista& l) {
    Img (*tipos[])(int) = {moradia, taverna, mercado, capela, forja, posto, torre, campo};
    const char* nomes[] = {"moradia", "taverna", "mercado", "capela", "forja", "posto", "torre", "campo"};
    for (int i = 0; i < 8; ++i)
        for (int n = 1; n <= 3; ++n) l.emplace_back(std::format("{}_n{}", nomes[i], n), tipos[i](n));
    for (const auto& [w, h] : {std::pair{3, 2}, {4, 3}, {5, 3}, {3, 3}, {2, 2}}) l.emplace_back(std::format("obra_{}x{}", w, h), obra(w, h));
    l.emplace_back("icone_comida", iconeComida());
    // Aldeões: 4 homens e, desde a 1.30.1, 4 mulheres (4 a 7)
    const char* cores[8][4] = {{"#d0a080", "#4a3020", "#5a6a4a", "#3a2a1a"},
                               {"#e0b898", "#8a5a2a", "#6a4a5a", "#c8b890"},
                               {"#b08060", "#2a2020", "#4a5a6a", "#5a4030"},
                               {"#c89878", "#7a7a7a", "#6a5a3a", "#3a3a4a"},
                               {"#e0b898", "#5a3a22", "#5a6a4a", "#5a4030"},
                               {"#e8c0a0", "#c8a050", "#6a4a5a", "#c8b890"},
                               {"#8a5a3a", "#1a1616", "#4a5a6a", "#5a4030"},
                               {"#d0a890", "#9a9a9a", "#7a5a30", "#5a4030"}};
    const char* dirs[] = {"baixo", "cima", "lado"};
    for (int v = 0; v < 8; ++v) {
        AparenciaNpc a{hex(cores[v][0]), hex(cores[v][1]), hex(cores[v][2]), hex(cores[v][3])};
        a.saia = v % 2 == 1 || v >= 4;
        a.chapeu = v == 2 || v == 6;
        a.capuz = v == 3;
        for (int d = 0; d < 3; ++d)
            for (int q = 0; q < 4; ++q) l.emplace_back(std::format("aldeao_{}_{}_{}", v, dirs[d], q), morador(a, d, q));
    }
    // 1.39: os emissários dos povos (mais largos: capa, pele de lobo) e quem os lidera, parado de frente
    const std::pair<const char*, std::array<const char*, 4>> povos[] = {{"elfos", {"#e8c0a0", "#d8d4c0", "#5a7a34", "#e0dcc8"}},
                                                                       {"tribos", {"#d8a884", "#c8963c", "#5a4030", "#8a8480"}},
                                                                       {"anoes", {"#d0a080", "#a03a1c", "#5a3a24", "#7a7a84"}},
                                                                       {"ordem", {"#e0b898", "#1e2028", "#2c3f74", "#c09040"}},
                                                                       {"culto", {"#3a3434", "#8a857c", "#8a857c", "#6a4a3a"}}};
    auto largo = [](const Img& m, int w, int h) {
        Img t(w, h);
        t.colar(m, (w - m.w) / 2, h - m.h);
        return t;
    };
    for (const auto& [id, c] : povos) {
        AparenciaNpc a{hex(c[0]), hex(c[1]), hex(c[2]), hex(c[3])};
        const std::string povo = id;
        a.barba = povo == "tribos" || povo == "anoes";
        a.elmo = povo == "anoes";
        a.capuz = povo == "culto";
        a.saia = povo == "elfos" || povo == "ordem";
        for (int d = 0; d < 3; ++d)
            for (int q = 0; q < 4; ++q) l.emplace_back(std::format("emissario_{}_{}_{}", povo, dirs[d], q), largo(morador(a, d, q), 20, 24));
        l.emplace_back("chefe_" + povo, largo(morador(a, 0, 0), 24, 26));
        if (povo == "tribos") l.emplace_back("guerreira_tribos", largo(morador(a, 0, 0), 24, 26));
    }
    // 1.39: as construções e os enfeites das terras deles (a arte vem de Assets/Arte)
    const std::tuple<const char*, int, int> terras[] = {
        {"elfos_salao", 96, 104}, {"elfos_casa", 64, 52},  {"elfos_poste", 20, 44},  {"elfos_arvore", 44, 56},
        {"tribos_salao", 112, 76}, {"tribos_tenda", 64, 54}, {"tribos_totem", 24, 46}, {"tribos_fogueira", 48, 42},
        {"anoes_portao", 104, 82}, {"anoes_casa", 72, 54},  {"anoes_runa", 36, 42},   {"anoes_vagoneta", 32, 28},
        {"ordem_torre", 80, 88},  {"ordem_cristal", 26, 38}, {"culto_santuario", 88, 70}, {"culto_braseiro", 22, 32}};
    for (const auto& [n, w, h] : terras) {
        Img t(w, h);
        t.rect(1, h / 3, w - 2, h - h / 3 - 1, hex("#6e6a62"));
        t.contornar(CONTORNO);
        l.emplace_back(std::string("povo_") + n, t);
    }
}

// ---------- Inimigos (fase 6): 2 quadros, virados para a direita ----------

Img inimigoSombra(int q) {
    Img t(16, 16);
    const int b = q;  // flutua 1 px
    t.elipse(8, 9 - b, 6, 6, hex("#2e2440"));
    t.elipse(8, 8 - b, 5, 4, hex("#423658"));
    t.elipse(7, 6 - b, 2, 1, hex("#5a4a76"));
    for (int i = 0; i < 4; ++i) t.px(3 + i * 3, 15 - (i + q) % 2, hex("#2e2440"));  // fiapos de fumaça
    t.px(6, 7 - b, hex("#e04040"));
    t.px(10, 7 - b, hex("#e04040"));
    t.px(6, 6 - b, hex("#ff9090"));
    t.contornar(hex("#0a080c"));
    return t;
}

Img inimigoLobo(int q) {
    Img t(20, 16);
    const Cor pelo = hex("#3a3632"), escuro = hex("#24201e");
    t.elipse(9, 9, 7, 4, pelo);                   // corpo
    t.elipse(16, 7, 3, 3, pelo);                  // cabeça
    t.rect(18, 7, 2, 2, escuro);                  // focinho
    t.px(17, 6, hex("#e0d040"));                  // olho amarelo
    t.rect(14, 3, 2, 3, escuro);                  // orelha
    t.linha(2, 8, 0, 5 + q, pelo);                // rabo
    const int p = q ? 1 : -1;
    for (const int x : {4, 7, 12, 15}) t.rect(x + (x % 2 ? p : -p), 12, 2, 3, escuro);  // patas
    std::mt19937 r(6000 + q);
    t.salpicar(r, 10, hex("#4a2a3a"));  // manchas corrompidas
    t.contornar(CONTORNO);
    return t;
}

Img inimigoEsqueleto(int q) {
    Img t(16, 24);
    const Cor osso = hex("#c8c0a8"), sombraO = hex("#8a8270");
    t.elipse(8, 5, 4, 4, osso);
    t.px(6, 5, hex("#1a1414"));
    t.px(9, 5, hex("#1a1414"));
    t.rect(6, 8, 5, 1, sombraO);
    t.rect(7, 10, 2, 8, osso);                   // coluna
    for (int y = 11; y < 16; y += 2) t.rect(4, y, 8, 1, osso);  // costelas
    t.rect(3 - q, 11, 1, 6, osso);
    t.rect(12 + q, 11, 1, 6, osso);
    t.linha(13 + q, 10, 15, 4, hex("#7a7a82"));   // espada velha
    t.rect(5, 18, 2, 5 - q, osso);
    t.rect(9, 18, 2, 4 + q, osso);
    t.contornar(CONTORNO);
    return t;
}

Img inimigoCavaleiro(int q) {
    Img t(32, 40);
    const Cor placa = hex("#3a3c48"), placaC = hex("#5a5c6a"), capa = hex("#4a1820");
    t.rect(6, 12, 20, 18, capa);                 // capa rasgada
    for (int x = 6; x < 26; x += 3) t.px(x, 30 + (x / 3 + q) % 3, capa);
    t.rect(9, 10, 14, 16, placa);                // couraça
    t.rect(9, 10, 14, 2, placaC);
    t.rect(15, 12, 2, 12, placaC);
    t.elipse(16, 7, 5, 5, placa);                // elmo
    t.rect(12, 7, 9, 1, hex("#e03030"));         // fresta com brilho vermelho
    t.rect(14, 1, 4, 3, placaC);                 // crista
    t.rect(10, 26, 5, 11 - q, placa);            // pernas
    t.rect(17, 26, 5, 10 + q, placa);
    t.linha(25, 8 + q, 30, 34, hex("#9a9aa8"));  // espada grande
    t.linha(26, 8 + q, 31, 34, hex("#6a6a78"));
    t.rect(23, 14 + q, 6, 2, hex("#6a5020"));
    std::mt19937 r(6100 + q);
    t.salpicar(r, 25, hex("#2a1a2a"), 6, 0, 26, 36);
    t.contornar(hex("#0a080c"));
    return t;
}

Img escada(bool desce) {
    Img t(16, 16);
    t.rect(1, 2, 14, 13, hex("#2a2622"));
    for (int i = 0; i < 4; ++i) {
        const int y = desce ? 3 + i * 3 : 12 - i * 3;
        t.rect(2 + i, y, 12 - i * 2, 2, clarear(hex("#6a665f"), -0.12f * i));
    }
    t.contornar(CONTORNO);
    return t;
}

void fase6(Lista& l) {
    for (int q = 0; q < 2; ++q) {
        l.emplace_back(std::format("inimigo_sombra_{}", q), inimigoSombra(q));
        l.emplace_back(std::format("inimigo_lobo_{}", q), inimigoLobo(q));
        l.emplace_back(std::format("inimigo_esqueleto_{}", q), inimigoEsqueleto(q));
        l.emplace_back(std::format("inimigo_cavaleiro_caido_{}", q), inimigoCavaleiro(q));
    }
    const char* dirs[] = {"baixo", "cima", "lado"};
    for (int d = 0; d < 3; ++d)
        for (int q = 0; q < 2; ++q) l.emplace_back(std::format("heroi_{}_espada_{}", dirs[d], q), heroi(d, 4 + q, true));
    l.emplace_back("escada_desce", escada(true));
    l.emplace_back("escada_sobe", escada(false));
}

// ---------- Fase 7: enfeites das eras e o dragão ----------

Img fonte() {
    Img t(32, 28);
    t.elipse(16, 22, 15, 5, hex("#000000", 80));
    t.elipse(16, 19, 14, 6, hex("#b8b0a0"));        // bacia de pedra clara
    t.elipse(16, 18, 11, 4, hex("#3a7ab0"));        // água
    t.elipse(14, 17, 4, 1, hex("#9ad0f0"));
    t.rect(14, 6, 4, 12, hex("#c8c0b0"));           // coluna
    t.elipse(16, 6, 5, 2, hex("#d8d0c0"));          // prato de cima
    for (int i = 0; i < 4; ++i) t.px(11 + i * 3, 8 + i % 2, hex("#9ad0f0"));  // jorros
    t.rect(15, 2, 2, 4, hex("#9ad0f0"));
    t.contornar(CONTORNO);
    return t;
}

Img estandarte(int variante) {
    static const char* cores[] = {"#8a2a2a", "#2a4a8a", "#6a2a7a"};
    Img t(12, 34);
    t.rect(1, 2, 1, 32, hex("#4a3a2a"));
    t.px(1, 1, hex("#d8b048"));
    const Cor c = hex(cores[variante % 3]);
    t.rect(2, 4, 9, 18, c);
    t.rect(2, 4, 9, 2, clarear(c, 0.2f));
    for (int x = 2; x < 11; x += 2) t.px(x, 22, c);  // franja
    t.rect(4, 10, 5, 5, hex("#d8b048"));  // brasão dourado
    t.px(6, 12, c);
    t.contornar(CONTORNO);
    return t;
}

Img cristal() {
    Img t(12, 22);
    t.elipse(6, 20, 5, 1, hex("#000000", 70));
    for (int y = 0; y < 18; ++y) {
        const int meia = y < 6 ? y / 2 + 1 : (18 - y) / 3 + 1;
        t.rect(6 - meia, 1 + y, meia * 2, 1, y % 3 ? hex("#6ac8f0") : hex("#8ad8ff"));
    }
    t.rect(5, 3, 1, 10, hex("#e0f8ff"));
    t.contornar(hex("#1a3a5a"));
    return t;
}

Img lampiao() {
    Img t(10, 26);
    t.rect(4, 8, 2, 18, hex("#3a3a42"));
    t.rect(2, 2, 6, 7, hex("#2a2a32"));
    t.rect(3, 3, 4, 5, hex("#f0d080"));
    t.px(4, 4, hex("#fff8e0"));
    t.rect(1, 1, 8, 1, hex("#3a3a42"));
    t.rect(3, 24, 4, 2, hex("#3a3a42"));
    t.contornar(CONTORNO);
    return t;
}

Img dragao(int q) {
    Img t(72, 44);
    const Cor escama = hex("#c84a2a"), escura = hex("#8a2a1a"), ventre = hex("#f0b048");
    // Corpo e pescoço
    t.elipse(36, 24, 14, 6, escama);
    t.elipse(36, 26, 10, 3, ventre);
    t.elipse(54, 18, 5, 3, escama);
    t.elipse(60, 16, 5, 3, escama);  // cabeça
    t.px(62, 15, hex("#f0f060"));
    t.linha(63, 13, 66, 10, escura);  // chifre
    // Cauda
    t.linha(22, 24, 6, 28, escama);
    t.linha(22, 25, 6, 29, escura);
    t.rect(2, 27, 4, 3, escura);
    // Asas (sobem e descem)
    const int a = q == 0 ? -16 : -4;
    for (int i = 0; i < 14; ++i) {
        t.linha(30 + i, 20, 22 + i * 2, 20 + a + std::abs(i - 7), i % 3 ? escama : escura);
        t.linha(40 - i, 20, 50 - i * 2 + 8, 20 + a + std::abs(i - 7) + 2, i % 3 ? escura : escama);
    }
    t.contornar(CONTORNO);
    return t;
}

void fase7(Lista& l) {
    l.emplace_back("fonte", fonte());
    for (int v = 0; v < 3; ++v) l.emplace_back(std::format("estandarte_{}", v), estandarte(v));
    l.emplace_back("cristal", cristal());
    l.emplace_back("lampiao", lampiao());
    for (int q = 0; q < 2; ++q) l.emplace_back(std::format("dragao_{}", q), dragao(q));
}

// ---------- Interface e efeitos ----------

Img icone(int tipo) {
    Img t(10, 10);
    if (tipo == 0) {  // madeira
        t.rect(1, 3, 8, 4, hex("#6e5238"));
        t.rect(1, 3, 8, 1, hex("#8a6a48"));
        t.elipse(8, 5, 1, 2, hex("#b09068"));
        t.px(8, 5, hex("#6e5238"));
    } else if (tipo == 1) {  // pedra
        t.elipse(5, 5, 4, 3, hex("#77736c"));
        t.elipse(4, 4, 2, 1, hex("#9a968e"));
    } else {  // ouro
        t.elipse(5, 6, 4, 2, hex("#a8842e"));
        t.elipse(5, 4, 4, 2, hex("#e0bc50"));
        t.px(4, 3, hex("#fff0a0"));
    }
    t.contornar(CONTORNO);
    return t;
}

Img luz() {
    Img t(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const float d = std::hypot(x - 31.5f, y - 31.5f) / 32.0f;
            const float a = std::max(0.0f, 1.0f - d);
            t.px(x, y, (static_cast<Cor>(a * a * 255) << 24) | 0xFFFFFF);
        }
    return t;
}

Img sombra() {
    Img t(16, 6);
    t.elipse(8, 3, 7, 2, hex("#000000", 90));
    t.elipse(8, 3, 5, 1, hex("#000000", 120));
    return t;
}

}  // namespace

Img iconeCoroa(int lado) {
    // Desenhada em 32×32 e ampliada sem borrar (pixel art)
    Img b(32, 32);
    b.elipse(16, 16, 15, 15, hex("#1a1214"));
    b.elipse(16, 16, 14, 14, hex("#3a1a1c"));
    b.elipse(16, 22, 10, 5, hex("#6a2a1a"));  // brasas embaixo
    b.elipse(16, 23, 6, 2, hex("#c04a1c"));
    const Cor ouro = hex("#d8a838"), ouroC = hex("#f0d070"), ouroE = hex("#8a6420");
    b.rect(7, 17, 18, 5, ouro);  // aro
    b.rect(7, 17, 18, 1, ouroC);
    b.rect(7, 21, 18, 1, ouroE);
    for (const int x : {7, 14, 21}) {  // pontas
        for (int y = 0; y < 8; ++y) b.rect(x + y / 3, 9 + y, 4 - (y / 3) * 2 + 2, 1, ouro);
        b.px(x + 2, 8, ouroC);
    }
    b.px(16, 19, hex("#c02a3a"));  // joias
    b.px(10, 19, hex("#3a7ad0"));
    b.px(22, 19, hex("#3a7ad0"));
    b.contornar(CONTORNO);
    Img t(lado, lado);
    for (int y = 0; y < lado; ++y)
        for (int x = 0; x < lado; ++x) t.px(x, y, b.em(x * 32 / lado, y * 32 / lado));
    return t;
}

// ---------- Fase 9: fragmentos da Queda e monumentos ----------

// Pergaminho caído com selo vermelho; o quadro 1 tem um brilho (para ser achado)
Img pista(int q) {
    Img t(14, 12);
    const Cor papel = hex("#d8c8a0"), sombra = hex("#a89870"), rolo = hex("#b8a478");
    t.elipse(7, 10, 6, 1, hex("#000000", 80));
    t.rect(2, 4, 10, 5, papel);
    t.rect(2, 8, 10, 1, sombra);
    t.rect(1, 3, 2, 7, rolo);
    t.rect(11, 3, 2, 7, rolo);
    t.linha(4, 5, 9, 5, hex("#6a5a48"));
    t.linha(4, 7, 8, 7, hex("#6a5a48"));
    t.rect(6, 6, 2, 2, hex("#a02828"));  // selo
    t.contornar(CONTORNO);
    if (q == 1) {
        t.px(11, 1, hex("#fff8d0"));
        t.px(10, 1, hex("#ffe890", 180));
        t.px(12, 1, hex("#ffe890", 180));
        t.px(11, 0, hex("#ffe890", 180));
        t.px(11, 2, hex("#ffe890", 180));
    }
    return t;
}

// Memorial das Cinzas: obelisco de pedra escura com placa e velas
Img memorial() {
    std::mt19937 r(9100);
    Img t(32, 56);
    t.elipse(16, 54, 15, 2, hex("#000000", 90));
    t.rect(4, 44, 24, 10, hex("#4a4642"));  // degrau
    t.rect(4, 44, 24, 1, hex("#5e5a55"));
    t.rect(9, 10, 14, 35, hex("#55514c"));  // obelisco
    t.rect(9, 10, 2, 35, hex("#6a665f"));
    t.rect(21, 10, 2, 35, hex("#403c38"));
    for (int y = 0; y < 8; ++y) {  // ponta (estreita no alto)
        const int l = 2 + y + y / 2;
        t.rect(16 - l / 2, 2 + y, l, 1, hex("#55514c"));
    }
    t.salpicar(r, 40, hex("#3c3834"), 9, 10, 23, 44);
    t.rect(11, 24, 10, 8, hex("#8a7a5a"));  // placa de bronze
    for (int y = 26; y < 31; y += 2) t.rect(12, y, 8, 1, hex("#5a4a34"));
    for (const int x : {6, 25}) {  // velas
        t.rect(x, 38, 2, 6, hex("#e0d8c0"));
        t.px(x, 36, hex("#ffb040"));
        t.px(x + 1, 37, hex("#ff8020"));
    }
    t.contornar(CONTORNO);
    return t;
}

// Jardim dos Heróis: canteiros floridos, sebe baixa e uma pedra com nomes
Img jardim() {
    std::mt19937 r(9200);
    Img t(48, 40);
    t.rect(1, 8, 46, 30, hex("#3a5a2a"));  // gramado
    t.salpicar(r, 120, hex("#4a6e34"), 1, 8, 47, 38);
    for (int x = 1; x < 47; x += 2) t.rect(x, 8, 2, 3, hex(x % 4 ? "#2e4a22" : "#365a28"));  // sebe
    const char* flores[] = {"#e86a7a", "#f0d060", "#8ab0f0", "#f0f0f0", "#d070d0"};
    for (int c = 0; c < 3; ++c) {  // canteiros
        const int x0 = 4 + c * 15;
        t.rect(x0, 16, 11, 7, hex("#4a3424"));
        for (int i = 0; i < 9; ++i) t.px(x0 + 1 + static_cast<int>(r() % 9), 17 + static_cast<int>(r() % 5), hex(flores[(c + i) % 5]));
    }
    t.rect(19, 27, 10, 9, hex("#6a665f"));  // pedra dos nomes
    t.rect(19, 27, 10, 1, hex("#8a857c"));
    for (int y = 29; y < 35; y += 2) t.rect(21, y, 6, 1, hex("#4a4642"));
    t.contornar(CONTORNO);
    return t;
}

// Estátua do Herdeiro: o herói em pedra clara, de capa e espada, sobre um pedestal
Img estatua() {
    Img t(32, 72);
    t.elipse(16, 70, 15, 2, hex("#000000", 90));
    const Cor pedra = hex("#9a958c"), clara = hex("#b8b2a6"), escura = hex("#6e6a62");
    t.rect(5, 52, 22, 18, hex("#5a5650"));  // pedestal
    t.rect(5, 52, 22, 2, hex("#76716a"));
    t.rect(9, 58, 14, 6, hex("#8a7a5a"));   // placa
    t.rect(9, 23, 13, 28, escura);          // capa
    t.rect(11, 22, 9, 14, pedra);           // tronco
    t.rect(11, 22, 2, 14, clara);
    t.rect(11, 34, 9, 1, escura);           // cinto
    t.rect(12, 36, 3, 16, pedra);           // pernas
    t.rect(16, 36, 3, 16, escura);
    t.rect(9, 23, 2, 11, pedra);            // braço esquerdo, junto ao corpo
    t.rect(20, 17, 2, 8, clara);            // braço direito erguido
    t.rect(14, 20, 3, 2, escura);           // pescoço
    t.rect(13, 13, 6, 7, pedra);            // cabeça
    t.rect(13, 13, 2, 7, clara);
    t.rect(13, 11, 6, 2, clara);            // coroa
    for (const int x : {13, 15, 18}) t.px(x, 10, clara);
    t.rect(21, 3, 2, 13, clara);            // espada erguida para o céu
    t.rect(19, 15, 6, 1, escura);
    t.contornar(CONTORNO);
    return t;
}

// 1.36: as grandes obras (a arte está em Assets/Arte; aqui, só a forma de reserva)
Img grandeObra(int l, int a, bool verde) {
    Img t(l, a);
    t.rect(1, a - a / 3, l - 2, a / 3 - 1, hex(verde ? "#4a6a34" : "#6e6a62"));
    t.rect(l / 4, 1, l / 2, a - 2, hex(verde ? "#7a5a3a" : "#9a958c"));
    t.contornar(CONTORNO);
    return t;
}

void fase9(Lista& l) {
    l.emplace_back("farol_n1", grandeObra(48, 28, false));
    l.emplace_back("farol_n2", grandeObra(48, 60, false));
    l.emplace_back("farol_n3", grandeObra(48, 122, false));
    l.emplace_back("biblioteca_n1", grandeObra(80, 46, false));
    l.emplace_back("biblioteca_n2", grandeObra(80, 60, false));
    l.emplace_back("biblioteca_n3", grandeObra(80, 76, false));
    l.emplace_back("jardim_reis_n1", grandeObra(80, 38, true));
    l.emplace_back("jardim_reis_n2", grandeObra(80, 46, true));
    l.emplace_back("jardim_reis_n3", grandeObra(80, 60, true));
    l.emplace_back("pista_0", pista(0));
    l.emplace_back("pista_1", pista(1));
    l.emplace_back("memorial_n1", memorial());
    l.emplace_back("jardim_n1", jardim());
    l.emplace_back("estatua_n1", estatua());
}

// ---------- Fase 10: festival e estrela caída ----------

// Lanterna de papel num poste
Img lanternaFesta() {
    Img t(10, 24);
    t.rect(4, 6, 2, 18, hex("#4a3828"));
    t.rect(1, 2, 8, 2, hex("#5a4632"));
    t.elipse(5, 9, 3, 4, hex("#e08a3a"));
    t.elipse(5, 9, 2, 3, hex("#f8c870"));
    t.rect(4, 13, 2, 1, hex("#a05a2a"));
    t.contornar(CONTORNO);
    return t;
}

// Barraca de feira com toldo listrado
Img barracaFesta() {
    std::mt19937 r(9300);
    Img t(32, 32);
    t.elipse(16, 30, 15, 2, hex("#000000", 90));
    for (const int x : {3, 27}) t.rect(x, 8, 2, 22, hex("#5a4430"));
    for (int x = 1; x < 31; ++x) t.rect(x, 4 + (x % 8 < 4 ? 0 : 1), 1, 7, hex(x / 4 % 2 ? "#c83a3a" : "#f0e0c0"));  // toldo
    t.rect(2, 20, 28, 9, hex("#7a5a3a"));  // balcão
    t.rect(2, 20, 28, 2, hex("#9a7a52"));
    const char* coisas[] = {"#e0a040", "#c84030", "#70a040", "#f0d070"};
    for (int i = 0; i < 6; ++i) t.elipse(6 + i * 4, 18, 1, 1, hex(coisas[r() % 4]));  // frutas e pães
    t.contornar(CONTORNO);
    return t;
}

// Cordão de bandeirolas entre dois postes
Img bandeirolas() {
    Img t(48, 22);
    for (const int x : {1, 45}) t.rect(x, 2, 2, 20, hex("#5a4430"));
    const char* cores[] = {"#c83a3a", "#e8c040", "#3a7ad0", "#4aa050"};
    for (int x = 3; x < 45; ++x) {
        const int y = 4 + static_cast<int>(4.0f * std::sin((x - 3) / 42.0f * 3.14159f));
        t.px(x, y, hex("#d8d0b8"));
        if ((x - 3) % 6 == 1)
            for (int k = 0; k < 4; ++k) t.rect(x, y + 1 + k, 4 - k, 1, hex(cores[(x / 6) % 4]));
    }
    t.contornar(CONTORNO);
    return t;
}

// Mesa de banquete com pão, frutas e um leitão
Img mesaBanquete() {
    Img t(32, 22);
    t.elipse(16, 20, 15, 2, hex("#000000", 90));
    t.rect(1, 8, 30, 6, hex("#8a6a48"));
    t.rect(1, 8, 30, 1, hex("#a88a62"));
    t.rect(1, 9, 30, 3, hex("#e8e0d0"));  // toalha
    for (const int x : {3, 27}) t.rect(x, 14, 2, 6, hex("#5a4430"));
    t.elipse(16, 6, 5, 3, hex("#c8784a"));  // leitão
    t.elipse(7, 7, 2, 1, hex("#d8a860"));   // pão
    t.elipse(25, 7, 2, 1, hex("#c84040"));  // maçãs
    t.contornar(CONTORNO);
    return t;
}

// Estrela caída: pedra escura com veios brilhantes; aberta, sobra a cratera
Img meteorito(bool aberto) {
    Img t(16, 12);
    t.elipse(8, 9, 7, 2, hex("#2a2420"));  // cratera
    if (!aberto) {
        t.elipse(8, 6, 5, 4, hex("#3a3440"));
        t.elipse(7, 5, 3, 2, hex("#4e4858"));
        t.px(6, 6, hex("#8ad0ff"));
        t.px(9, 5, hex("#c8f0ff"));
        t.px(10, 7, hex("#8ad0ff"));
    } else {
        t.px(6, 9, hex("#5a90b0"));
        t.px(10, 8, hex("#5a90b0"));
    }
    t.contornar(CONTORNO);
    return t;
}

void fase10(Lista& l) {
    l.emplace_back("lanterna_festa", lanternaFesta());
    l.emplace_back("barraca_festa", barracaFesta());
    l.emplace_back("bandeirolas", bandeirolas());
    l.emplace_back("mesa_banquete", mesaBanquete());
    l.emplace_back("meteorito", meteorito(false));
    l.emplace_back("meteorito_aberto", meteorito(true));
}

// ---------- Fase 11: minas, cristais, o Coração da Floresta e o Golem de Cinzas ----------

// Aranha das minas: corpo escuro com lascas de cristal nas costas; as pernas alternam a cada quadro
Img aranha(int q) {
    Img t(20, 14);
    const Cor corpo = hex("#2c2832"), perna = hex("#1e1a22");
    for (int i = 0; i < 4; ++i) {  // 4 pernas de cada lado
        const int y = 5 + i * 2, d = (i + q) % 2;
        t.linha(7, y, 1 + d, y + 3 - d, perna);
        t.linha(13, y, 19 - d, y + 3 - d, perna);
    }
    t.elipse(10, 8, 5, 4, corpo);          // abdômen
    t.elipse(10, 4, 3, 2, hex("#3a3442"));  // cabeça
    t.px(9, 3, hex("#70f0a0"));             // olhos verdes
    t.px(11, 3, hex("#70f0a0"));
    t.px(8, 7, hex("#8ad8ff"));             // lascas de cristal
    t.px(11, 6, hex("#c8f0ff"));
    t.px(12, 9, hex("#6ac8f0"));
    t.contornar(hex("#0a080c"));
    return t;
}

// Golem de cinzas (q = quadro) ou o guardião de cristal (depois do rito)
Img golem(int q, bool guardiao) {
    std::mt19937 r(guardiao ? 6300 : 6200 + q);
    Img t(32, 40);
    const Cor pedra = guardiao ? hex("#7a8a98") : hex("#4a4642"), clara = guardiao ? hex("#a8c0d0") : hex("#625d57");
    const Cor brilho = guardiao ? hex("#8ad8ff") : hex("#ff8a30"), nucleo = guardiao ? hex("#e0f8ff") : hex("#ffd070");
    const int a = guardiao ? 0 : q;  // os braços balançam
    t.rect(10, 26, 5, 12, pedra);            // pernas
    t.rect(18, 26, 5, 12, pedra);
    t.rect(8, 10, 17, 18, pedra);            // tronco
    t.rect(8, 10, 17, 2, clara);
    t.rect(2, 12 + a, 6, 16, pedra);         // braços grandes
    t.rect(25, 12 - a, 6, 16, pedra);
    t.rect(1, 26 + a, 7, 5, clara);          // punhos
    t.rect(25, 26 - a, 7, 5, clara);
    t.rect(11, 3, 11, 8, pedra);             // cabeça
    t.rect(13, 6, 2, 2, brilho);             // olhos
    t.rect(18, 6, 2, 2, brilho);
    t.salpicar(r, 30, clarear(pedra, -0.25f), 2, 3, 31, 38);
    // Rachaduras com a brasa (ou a luz do cristal) aparecendo
    t.linha(12, 13, 15, 20, brilho);
    t.linha(21, 12, 19, 18, brilho);
    t.linha(4, 16 + a, 6, 22 + a, brilho);
    t.elipse(16, 18, 3, 3, brilho);          // o coração no peito
    t.elipse(16, 18, 1, 1, nucleo);
    if (guardiao)
        for (const int x : {9, 23}) t.rect(x, 7, 2, 4, hex("#c8f0ff")), t.px(x, 6, hex("#ffffff"));  // cristais nos ombros
    t.contornar(hex("#0a080c"));
    return t;
}

// Coração da Floresta: altar de pedra tomado por raízes de cinza, ou limpo, com musgo e luz verde
Img altar(bool puro) {
    std::mt19937 r(puro ? 6500 : 6400);
    Img t(24, 22);
    t.elipse(12, 20, 11, 2, hex("#000000", 90));
    const Cor pedra = puro ? hex("#8a8678") : hex("#57534d");
    t.rect(3, 13, 18, 7, pedra);             // base
    t.rect(3, 13, 18, 1, clarear(pedra, 0.2f));
    t.rect(7, 5, 10, 9, pedra);              // pedra de cima
    t.rect(7, 5, 10, 1, clarear(pedra, 0.2f));
    t.elipse(12, 9, 3, 3, puro ? hex("#7af0a0") : hex("#3a1010"));  // o coração
    t.elipse(12, 9, 1, 1, puro ? hex("#f0fff0") : hex("#e04020"));
    if (puro) {
        t.salpicar(r, 26, hex("#4a7a3a"), 3, 5, 21, 20);  // musgo
        const char* flores[] = {"#f0f0f0", "#f0d060", "#e8a0c0"};
        for (int i = 0; i < 6; ++i) t.px(3 + static_cast<int>(r() % 18), 18 + static_cast<int>(r() % 2), hex(flores[i % 3]));
    } else {
        // Raízes de cinza abraçando a pedra
        for (int i = 0; i < 5; ++i) {
            const int x = 4 + i * 4;
            t.linha(x, 20, 12 + (i - 2), 6 + i % 2, hex("#2a2420"));
            t.linha(x + 1, 20, 12 + (i - 2), 7 + i % 2, hex("#3a322c"));
        }
        t.salpicar(r, 16, hex("#6a625a"), 3, 5, 21, 20);  // cinza
    }
    t.contornar(CONTORNO);
    return t;
}

// Entulho que fecha a passagem das minas: pedras e vigas quebradas
Img entulho() {
    std::mt19937 r(6600);
    Img t(16, 16);
    t.elipse(8, 13, 7, 3, hex("#5a5650"));
    t.elipse(5, 10, 4, 3, hex("#6a665f"));
    t.elipse(11, 9, 4, 4, hex("#625e57"));
    t.linha(1, 6, 14, 12, hex("#5a3f2a"));   // vigas
    t.linha(2, 5, 15, 11, hex("#74563c"));
    t.linha(3, 13, 13, 4, hex("#5a3f2a"));
    t.salpicar(r, 10, hex("#45423e"));
    t.contornar(CONTORNO);
    return t;
}

// Veio de cristal na rocha; minerado, sobram os buracos
Img veio(bool cheio) {
    std::mt19937 r(6700);
    Img t(16, 16);
    t.elipse(8, 10, 7, 5, hex("#4e4a52"));
    t.elipse(7, 8, 5, 3, hex("#5e5a62"));
    t.salpicar(r, 8, hex("#3c3842"));
    if (cheio) {
        for (const auto& [x, y, h] : {std::tuple{4, 9, 5}, {8, 7, 7}, {11, 9, 4}}) {
            t.rect(x, y - h + 3, 2, h, hex("#6ac8f0"));
            t.px(x, y - h + 3, hex("#e0f8ff"));
            t.px(x + 1, y - h + 4, hex("#8ad8ff"));
        }
    } else {
        for (const int x : {4, 8, 11}) t.rect(x, 9, 2, 2, hex("#26222a"));
    }
    t.contornar(CONTORNO);
    return t;
}

Img iconeCristal() {
    Img t(10, 10);
    for (int y = 0; y < 8; ++y) {
        const int meia = y < 3 ? y + 1 : (8 - y) / 2 + 1;
        t.rect(5 - meia, 1 + y, meia * 2, 1, y % 2 ? hex("#6ac8f0") : hex("#8ad8ff"));
    }
    t.px(4, 3, hex("#e0f8ff"));
    t.contornar(hex("#1a3a5a"));
    return t;
}

void fase11(Lista& l) {
    for (int q = 0; q < 2; ++q) {
        l.emplace_back(std::format("inimigo_aranha_{}", q), aranha(q));
        l.emplace_back(std::format("inimigo_golem_cinzas_{}", q), golem(q, false));
    }
    l.emplace_back("guardiao_cristal", golem(0, true));
    l.emplace_back("altar_corrompido", altar(false));
    l.emplace_back("altar_purificado", altar(true));
    l.emplace_back("entulho", entulho());
    l.emplace_back("veio_cristal", veio(true));
    l.emplace_back("veio_vazio", veio(false));
    l.emplace_back("icone_cristal", iconeCristal());
}

// ---------- Fase 14: a Guilda dos Aventureiros ----------

// Salão com telhado roxo, um escudo com espadas cruzadas na fachada e, nos níveis altos, estandartes e uma torre
Img guilda(int n) {
    Img t = predio(64, n == 3 ? 100 : 88, n == 1 ? 26 : 30, n, hex("#5a3a6a"), 5900 + n, 2);
    const int yParede = t.h - (n == 1 ? 26 : 30) - 2;
    // Escudo com duas espadas cruzadas sobre a porta
    const int cx = 32, cy = yParede - 6;
    t.rect(cx - 6, cy - 6, 12, 9, n == 1 ? hex("#6a4a2a") : hex("#2a4a8a"));
    for (int j = 0; j < 4; ++j) t.rect(cx - 5 + j, cy + 3 + j, 10 - j * 2, 1, n == 1 ? hex("#6a4a2a") : hex("#2a4a8a"));
    t.linha(cx - 7, cy - 7, cx + 6, cy + 5, hex("#c8c8d0"));
    t.linha(cx + 7, cy - 7, cx - 6, cy + 5, hex("#c8c8d0"));
    t.rect(cx - 1, cy - 2, 2, 2, hex("#d8b048"));
    if (n >= 2)  // estandartes nas laterais
        for (const int x : {4, 56}) {
            t.rect(x, yParede + 2, 1, 16, hex("#3a2a1a"));
            t.rect(x + 1, yParede + 2, 4, 9, hex("#6a2a7a"));
            t.px(x + 3, yParede + 5, hex("#d8b048"));
        }
    if (n == 3)  // torre de vigia com bandeira
        for (int j = 0; j < 14; ++j) t.rect(48, 4 + j, 8, 1, j < 3 ? hex("#3a4a6a") : hex("#77736c"));
    if (n == 3) t.rect(51, 0, 1, 5, hex("#3a2a1a")), t.rect(52, 0, 4, 3, hex("#d8b048"));
    t.contornar(CONTORNO);
    return t;
}

// ---------- Fase 13: a Muralha Leste, o portão e os soldados ----------

// Trecho de muralha (um tile de largura): 1 ruínas, 2 paliçada, 3 pedra, 4 fortificada com ameia
Img muralha(int nivel) {
    std::mt19937 r(7000 + nivel);
    if (nivel <= 1) {  // pedras caídas
        Img t(16, 12);
        t.elipse(5, 8, 4, 3, hex("#5f5c57"));
        t.elipse(11, 9, 4, 2, hex("#55524d"));
        t.elipse(9, 6, 3, 2, hex("#6a665f"));
        t.salpicar(r, 6, hex("#45423e"));
        t.contornar(CONTORNO);
        return t;
    }
    const int h = nivel == 2 ? 26 : nivel == 3 ? 28 : 32;
    Img t(16, h);
    if (nivel == 2) {  // troncos afiados
        for (int x = 1; x < 15; x += 5) {
            t.rect(x, 4, 4, h - 4, hex("#6e5238"));
            t.rect(x, 4, 1, h - 4, hex("#8a6a48"));
            t.rect(x + 1, 1, 2, 3, hex("#6e5238"));  // ponta
            t.px(x + 1, 0, hex("#8a6a48"));
        }
        t.rect(0, h - 10, 16, 2, hex("#4a3828"));  // amarra
    } else {
        const Cor pedra = nivel == 3 ? hex("#77736c") : hex("#85817a");
        const int topo = nivel == 4 ? 6 : 2;
        t.rect(0, topo, 16, h - topo, pedra);
        for (int y = topo + 3; y < h; y += 5)  // fiadas de pedra
            for (int x = (y / 5) % 2 * 4; x < 16; x += 8) t.rect(x, y, 1, 4, clarear(pedra, -0.25f)), t.rect(0, y + 4, 16, 1, clarear(pedra, -0.2f));
        t.rect(0, topo, 16, 1, clarear(pedra, 0.2f));
        if (nivel == 4) {  // ameias
            for (const int x : {0, 6, 12}) t.rect(x, 1, 4, 5, pedra), t.rect(x, 1, 4, 1, clarear(pedra, 0.2f));
        }
        t.salpicar(r, 14, clarear(pedra, -0.3f), 0, topo, 16, h);
    }
    t.contornar(CONTORNO);
    return t;
}

// Portão no vão da estrada (dois tiles de altura); quebrado, sobram tábuas soltas
Img portao(int nivel, bool quebrado) {
    std::mt19937 r(7100 + nivel);
    Img t(16, 40);
    const Cor madeira = nivel >= 4 ? hex("#4a4a52") : hex("#6e5238"), escura = nivel >= 4 ? hex("#2e2e36") : hex("#4a3828");
    if (quebrado) {
        t.rect(0, 30, 3, 10, escura);  // batentes
        t.rect(13, 30, 3, 10, escura);
        t.linha(2, 38, 7, 31, madeira);  // tábuas caídas
        t.linha(9, 39, 14, 34, madeira);
        t.salpicar(r, 8, hex("#3a3632"), 0, 30, 16, 40);
        t.contornar(CONTORNO);
        return t;
    }
    t.rect(0, 6, 16, 34, madeira);
    for (int x = 3; x < 16; x += 4) t.rect(x, 6, 1, 34, escura);  // tábuas
    if (nivel >= 3) for (const int y : {12, 24, 34}) t.rect(0, y, 16, 2, hex("#3a3a42"));  // faixas de ferro
    t.rect(0, 2, 16, 4, nivel == 2 ? hex("#5a4430") : hex("#77736c"));  // verga
    t.px(11, 22, hex("#c8a848"));  // argola
    t.contornar(CONTORNO);
    return t;
}

// Soldado do posto da guarda: elmo, túnica azul e lança (2 quadros andando)
Img soldado(int q) {
    Img t(16, 24);
    const Cor pele = hex("#d0a080"), tunica = hex("#3a5a8a"), ferro = hex("#8a8a96");
    t.rect(5, 18, 2, 6 - q, hex("#3a2a1a"));  // pernas
    t.rect(9, 18, 2, 5 + q, hex("#3a2a1a"));
    t.rect(4, 10, 8, 9, tunica);
    t.rect(4, 10, 8, 2, clarear(tunica, 0.2f));
    t.rect(7, 12, 2, 2, hex("#d8b048"));  // brasão
    t.rect(5, 5, 6, 5, pele);              // rosto
    t.rect(4, 2, 8, 4, ferro);             // elmo
    t.rect(4, 2, 8, 1, clarear(ferro, 0.25f));
    t.px(6, 7, hex("#2a1a14"));
    t.px(9, 7, hex("#2a1a14"));
    t.rect(13, 0, 1, 22, hex("#6e5238"));  // lança
    t.rect(12, 0, 3, 2, ferro);
    t.rect(12, 12, 2, 2, pele);            // mão
    t.contornar(CONTORNO);
    return t;
}

void fase13(Lista& l) {
    l.emplace_back("muralha_ruina", muralha(1));
    for (int n = 2; n <= 4; ++n) {
        l.emplace_back(std::format("muralha_n{}", n), muralha(n));
        l.emplace_back(std::format("portao_n{}", n), portao(n, false));
    }
    l.emplace_back("portao_quebrado", portao(2, true));
    for (int n = 1; n <= 3; ++n) l.emplace_back(std::format("guilda_n{}", n), guilda(n));  // fase 14
    for (int q = 0; q < 2; ++q) l.emplace_back(std::format("soldado_{}", q), soldado(q));
}

// ---------- Fase 15: vida cotidiana ----------

// Canteiro da horta: terra arada em sulcos com moldura de tábuas (escura quando regada)
Img canteiro(bool molhado) {
    std::mt19937 r(molhado ? 7302 : 7301);
    Img t(16, 16);
    const Cor terra = molhado ? hex("#3e2a1c") : hex("#6a4a30"), sulco = molhado ? hex("#2a1c12") : hex("#4e3622");
    t.rect(0, 0, 16, 16, hex("#5a4430"));  // tábuas
    t.rect(1, 1, 14, 14, terra);
    for (int y = 3; y < 15; y += 4) t.rect(2, y, 12, 1, sulco);
    t.salpicar(r, 10, clarear(terra, 0.15f), 1, 1, 15, 15);
    if (molhado) t.px(4, 6, hex("#6a8ab0")), t.px(11, 10, hex("#6a8ab0"));  // brilho da água
    t.rect(0, 0, 16, 1, hex("#7a6040"));
    return t;
}

// Planta da horta em 3 estágios (broto, crescendo, pronta)
Img planta(const std::string& cultura, int estagio) {
    Img t(16, 20);
    const Cor folha = hex("#4a8a3a"), folhaClara = hex("#6aaa4a");
    if (estagio == 0) {  // brotinhos nos sulcos
        for (const int x : {4, 11}) t.px(x, 17, folha), t.px(x - 1, 16, folhaClara), t.px(x + 1, 16, folha);
        return t;
    }
    if (cultura == "trigo") {
        const int alto = estagio == 1 ? 8 : 13;
        for (const int x : {2, 6, 10, 13}) {  // talos separados (o contorno não emenda as espigas)
            const int topo = 19 - alto + (x % 3);
            t.rect(x, topo, 1, 19 - topo, estagio == 2 ? hex("#a88838") : folha);
            if (estagio == 2) t.rect(x, topo - 1, 1, 4, hex("#e8c860")), t.px(x, topo - 2, hex("#f8e090"));
        }
    } else if (cultura == "abobora") {
        t.elipse(8, 16, estagio == 1 ? 5 : 6, 2, folha);  // ramas
        t.px(3, 15, folhaClara), t.px(13, 15, folhaClara);
        if (estagio == 2) {
            t.elipse(8, 15, 5, 4, hex("#d87a2a"));
            for (const int x : {5, 8, 11}) t.rect(x, 12, 1, 7, hex("#b85a1a"));
            t.rect(8, 10, 1, 2, hex("#4a6a2a"));  // cabinho
            t.px(6, 13, hex("#f0a050"));
        } else {
            t.elipse(8, 17, 2, 1, hex("#9aa04a"));  // aboborinha verde
        }
    } else {  // nabo: folhas para cima e a cabeça roxa e branca aparecendo
        const int alto = estagio == 1 ? 5 : 8;
        for (const int x : {5, 8, 11}) t.linha(x, 18, x + (x - 8) / 3, 18 - alto, x == 8 ? folhaClara : folha);
        if (estagio == 2) {
            t.elipse(8, 17, 3, 2, hex("#e8e0d8"));
            t.rect(5, 15, 7, 2, hex("#a04a8a"));
        }
    }
    t.contornar(CONTORNO);
    return t;
}

// Galinha branca ciscando (2 quadros: cabeça levanta e abaixa)
Img galinha(int q) {
    Img t(12, 11);
    const Cor pena = hex("#ece4d4"), sombraPena = hex("#c8bca8");
    t.elipse(5, 6, 4, 3, pena);
    t.rect(1, 4, 2, 3, sombraPena);  // rabo
    t.rect(4, 7, 4, 1, sombraPena);  // asa
    const int cy = q == 0 ? 2 : 4;   // cabeça
    t.rect(8, cy, 3, 3, pena);
    t.px(9, cy - 1, hex("#d83a2a"));  // crista
    t.px(11, cy + 1, hex("#e8a838"));  // bico
    t.px(9, cy + 1, hex("#1a1414"));
    t.px(4, 10, hex("#e8a838")), t.px(7, 10, hex("#e8a838"));  // pés
    t.contornar(CONTORNO);
    return t;
}

// Vaca malhada (2 quadros: pernas alternando)
Img vaca(int q) {
    Img t(24, 17);
    const Cor branco = hex("#e8e2d8"), malha = hex("#3a2a24");
    t.rect(3, 4, 15, 8, branco);
    t.rect(6, 5, 4, 3, malha), t.rect(13, 8, 3, 3, malha), t.rect(3, 9, 2, 2, malha);
    t.rect(18, 3, 5, 6, branco);  // cabeça
    t.rect(21, 7, 3, 2, hex("#e0a8a0"));  // focinho
    t.px(20, 5, hex("#1a1414"));
    t.px(18, 2, hex("#c8bca8")), t.px(22, 2, hex("#c8bca8"));  // chifrinhos
    t.rect(1, 5, 2, 1, branco), t.px(1, 6, malha);  // rabo
    for (int k = 0; k < 4; ++k) {
        const int x = 4 + k * 4 + (k >= 2 ? 1 : 0);
        t.rect(x, 12, 2, (k + q) % 2 ? 4 : 5, branco);
        t.px(x, (k + q) % 2 ? 15 : 16, malha);
    }
    t.rect(10, 12, 3, 1, hex("#e0a8a0"));  // úbere
    t.contornar(CONTORNO);
    return t;
}

// Galinheiro: casinha de tábuas sobre pés, rampa e cerquinha (nível 2: telhado de telha e ninhos)
Img galinheiro(int n) {
    std::mt19937 r(7400 + n);
    Img t(48, 40);
    const Cor madeira = hex("#7a5a3a"), escura = hex("#4e3826");
    // Cerquinha em volta do terreiro
    for (int x = 0; x < 48; x += 4) t.rect(x, 30, 1, 9, madeira);
    t.rect(0, 32, 48, 1, madeira), t.rect(0, 36, 48, 1, madeira);
    // Casinha
    t.rect(10, 14, 26, 16, madeira);
    for (int x = 12; x < 36; x += 4) t.rect(x, 14, 1, 16, escura);
    t.rect(10, 28, 2, 6, escura), t.rect(34, 28, 2, 6, escura);  // pés
    const Cor telha = n >= 2 ? hex("#9a4a32") : hex("#8a7a4a");
    for (int y = 0; y < 8; ++y) t.rect(8 + y, 13 - y, 30 - 2 * y, 1, y % 2 ? clarear(telha, -0.15f) : telha);
    t.rect(20, 20, 6, 8, hex("#2a1e16"));  // portinhola
    t.linha(22, 28, 30, 36, escura);       // rampa
    t.linha(23, 28, 31, 36, madeira);
    if (n >= 2) {
        t.rect(13, 18, 5, 3, hex("#c8a848")), t.px(15, 18, hex("#ece4d4"));  // ninho com ovo
        t.rect(28, 18, 5, 3, hex("#c8a848"));
    } else {
        t.salpicar(r, 10, hex("#5a4030"), 10, 14, 36, 30);  // tábuas velhas
    }
    t.salpicar(r, 12, hex("#c8b468"), 0, 34, 48, 40);  // palha no chão
    t.contornar(CONTORNO);
    return t;
}

// Curral: cerca de troncos, cocho e um abrigo coberto no fundo (nível 2: celeiro vermelho)
Img curral(int n) {
    std::mt19937 r(7500 + n);
    Img t(64, 52);
    const Cor madeira = hex("#7a5a3a"), escura = hex("#4e3826");
    // Abrigo no fundo
    const Cor parede = n >= 2 ? hex("#9a3a2a") : madeira;
    t.rect(20, 10, 30, 18, parede);
    for (int x = 22; x < 50; x += 4) t.rect(x, 10, 1, 18, clarear(parede, -0.2f));
    for (int y = 0; y < 8; ++y) t.rect(18 + y, 9 - y, 34 - 2 * y, 1, n >= 2 ? hex("#5a3a2a") : hex("#8a7a4a"));
    t.rect(30, 16, 10, 12, hex("#2a1e16"));
    if (n >= 2) t.linha(30, 16, 39, 27, hex("#e8e0d0")), t.linha(39, 16, 30, 27, hex("#e8e0d0"));  // porta em X
    // Cerca em volta
    for (int x = 0; x < 64; x += 6) t.rect(x, 26, 2, 25, escura);
    for (const int y : {30, 38, 46}) t.rect(0, y, 64, 2, madeira);
    t.rect(0, 26, 2, 25, escura), t.rect(62, 26, 2, 25, escura);
    // Cocho
    t.rect(6, 40, 12, 4, escura), t.rect(7, 40, 10, 1, hex("#6a8a3a"));
    t.salpicar(r, 16, hex("#8a7a4a"), 2, 28, 62, 50);
    t.contornar(CONTORNO);
    return t;
}

// Ícones 10×10 dos itens da vida cotidiana
Img iconeItem(const std::string& id) {
    Img t(10, 10);
    auto semente = [&](Cor c) {
        t.rect(2, 2, 6, 7, hex("#c8a878"));  // saquinho
        t.rect(3, 1, 4, 1, hex("#a8885a"));
        t.rect(3, 4, 4, 3, c);
    };
    if (id == "semente_nabo") semente(hex("#a04a8a"));
    else if (id == "semente_trigo") semente(hex("#e0c060"));
    else if (id == "semente_abobora") semente(hex("#d87a2a"));
    else if (id == "nabo") t.elipse(5, 6, 3, 3, hex("#e8e0d8")), t.rect(2, 4, 7, 2, hex("#a04a8a")), t.linha(4, 2, 3, 0, hex("#4a8a3a")), t.linha(6, 2, 7, 0, hex("#4a8a3a"));
    else if (id == "trigo") for (int x = 2; x < 9; x += 3) t.rect(x, 3, 1, 7, hex("#a88838")), t.rect(x - 1, 1, 3, 3, hex("#e0c060"));
    else if (id == "abobora") t.elipse(5, 6, 4, 3, hex("#d87a2a")), t.rect(5, 1, 1, 2, hex("#4a6a2a")), t.rect(3, 4, 1, 5, hex("#b85a1a")), t.rect(7, 4, 1, 5, hex("#b85a1a"));
    else if (id == "peixe" || id == "truta" || id == "peixe_dourado") {
        const Cor c = id == "peixe" ? hex("#7a9ab0") : id == "truta" ? hex("#8a9a6a") : hex("#e8b838");
        t.elipse(4, 5, 3, 2, c);
        t.rect(7, 4, 1, 3, c), t.rect(8, 3, 1, 5, c);  // rabo
        t.px(2, 4, hex("#1a1414"));
        if (id == "truta") t.px(4, 6, hex("#d86a5a")), t.px(5, 4, hex("#d86a5a"));
        if (id == "peixe_dourado") t.px(4, 4, hex("#fff0a0"));
    } else if (id == "ovo") t.elipse(5, 5, 3, 4, hex("#f0e8d8")), t.px(4, 3, hex("#ffffff"));
    else if (id == "leite") t.rect(3, 3, 4, 6, hex("#e8e8f0")), t.rect(4, 1, 2, 2, hex("#c8c8d0")), t.rect(3, 5, 4, 1, hex("#6a8ab0"));
    else {  // pratos: tigela com a cor da comida
        const Cor c = id == "sopa_nabo" ? hex("#c8a8c0") : id == "peixe_assado" ? hex("#a87a4a") : id == "omelete" ? hex("#f0d050")
                    : id == "pao" ? hex("#c8944a") : id == "ensopado" ? hex("#a8603a") : id == "torta_abobora" ? hex("#d87a2a")
                                                                                            : hex("#e8b838");
        if (id == "pao") t.elipse(5, 6, 4, 3, c), t.linha(3, 5, 7, 5, hex("#e8c070"));
        else if (id == "torta_abobora") t.rect(1, 5, 8, 4, hex("#c8944a")), t.rect(2, 4, 6, 2, c);
        else {
            t.rect(1, 5, 8, 3, hex("#8a6a48"));  // tigela
            t.rect(2, 8, 6, 1, hex("#6e5238"));
            t.rect(2, 4, 6, 1, c);
            if (id == "banquete") t.rect(1, 2, 2, 2, hex("#d87a2a")), t.rect(7, 2, 2, 2, hex("#c8944a"));  // fartura
        }
        t.px(4, 1, hex("#d8d8d8")), t.px(6, 2, hex("#d8d8d8"));  // vapor
    }
    t.contornar(CONTORNO);
    return t;
}

void fase15(Lista& l) {
    l.emplace_back("canteiro_seco", canteiro(false));
    l.emplace_back("canteiro_molhado", canteiro(true));
    for (const char* c : {"nabo", "trigo", "abobora"})
        for (int e = 0; e < 3; ++e) l.emplace_back(std::format("planta_{}_{}", c, e), planta(c, e));
    for (int q = 0; q < 2; ++q) {
        l.emplace_back(std::format("galinha_{}", q), galinha(q));
        l.emplace_back(std::format("vaca_{}", q), vaca(q));
    }
    for (int n = 1; n <= 2; ++n) {
        l.emplace_back(std::format("galinheiro_n{}", n), galinheiro(n));
        l.emplace_back(std::format("curral_n{}", n), curral(n));
    }
    for (const char* id : {"semente_nabo", "semente_trigo", "semente_abobora", "nabo", "trigo", "abobora", "peixe", "truta", "peixe_dourado",
                           "ovo", "leite", "sopa_nabo", "peixe_assado", "omelete", "pao", "ensopado", "torta_abobora", "banquete"})
        l.emplace_back(std::format("icone_{}", id), iconeItem(id));
}

// ---------- Fase 16: o castelo e o brasão ----------

// O castelo reconstruído: 2 = Torre de Menagem (torre esquerda e portão de pé), 3 = Salão Real (tudo inteiro,
// telhados vermelhos), 4 = Castelo Real (pedra branca, cúpulas azuis e a torre do meio). O castelo fica no alto do
// mapa: a imagem não passa de 112 px (o que subisse além sairia da tela). As bandeiras são penduradas nas muralhas
// pelo WorldRenderer (bandeirasCastelo), com as cores do brasão
Img castelo(int n) {
    if (n <= 1) return casteloRuina();
    const int oy = 0;
    std::mt19937 r(2000 + n);
    Img t(160, 112 + oy);
    const bool branca = n >= 4;
    const Cor pedra = branca ? hex("#cfc9be") : hex("#67635c"), clara = branca ? hex("#ebe6dc") : hex("#7d7970"),
              escura = branca ? hex("#a59e92") : hex("#47433f"), ouro = hex("#d8b048");
    auto blocos = [&](int x, int y, int w, int h) {
        y += oy;
        t.rect(x, y, w, h, pedra);
        for (int j = y; j < y + h; j += 5) {
            t.rect(x, j, w, 1, escura);
            for (int i = x + ((j / 5) % 2) * 4; i < x + w; i += 8) t.rect(i, j, 1, 5, escura);
        }
        t.rect(x, y, w, 2, clara);
    };
    // Telhado cônico com a ponta em (cx, topo) e a base em (cx ± meia, base)
    auto telhado = [&](int cx, int topo, int base, int meia, Cor c) {
        for (int y = topo; y <= base; ++y) {
            const int m = (y - topo) * meia / std::max(1, base - topo);
            t.rect(cx - m, y, 2 * m + 1, 1, (y - topo) % 3 == 2 ? clarear(c, -0.18f) : c);
            t.px(cx - m, y, clarear(c, 0.2f));
        }
        if (branca) t.px(cx, topo, ouro), t.px(cx, topo + 1, ouro);
    };
    // Muralha de fundo, agora inteira, com ameias
    blocos(16, 34, 128, 60);
    for (int x = 16; x < 144; x += 8) blocos(x, 28, 5, 6);
    // Torre esquerda (a de menagem) sempre de pé; com telhado, sem ameias
    blocos(2, 12, 30, 84);
    if (n < 3)
        for (int x = 2; x < 32; x += 7) blocos(x, 6, 4, 6);
    // Torre direita: ainda desabada na Torre de Menagem
    if (n >= 3) {
        blocos(128, 12, 30, 84);
    } else {
        blocos(130, 30, 28, 66);
        for (int k = 0; k < 18; ++k) t.px(130 + k * 3 / 2, 30 + oy - (k % 4), TRANSP);
    }
    // Castelo Real: a torre do meio, sobre o portão
    if (n >= 4) blocos(64, 14, 32, 22);
    // Telhados (da ponta, no alto da imagem, até o topo das torres)
    if (n >= 3) {
        const Cor tel = branca ? hex("#3a5aa8") : hex("#8a3a2a");
        telhado(17, 0, 12, 17, tel);
        telhado(143, 0, 12, 17, tel);
        if (n >= 4) telhado(80, 2, 14, 18, tel);
    }
    // Janelas: escuras na torre, acesas e com caixilho do Salão Real em diante
    const Cor vidro = n >= 3 ? hex("#e8b860") : hex("#110d0c");
    std::vector<std::pair<int, int>> janelas{{12, 30}, {12, 56}, {50, 50}, {104, 50}};
    if (n >= 3) janelas.push_back({140, 50});
    for (const auto& [x, y] : janelas) {
        t.rect(x, y + oy, 6, 10, vidro);
        t.elipse(x + 3, y + oy, 3, 2, vidro);
        if (n >= 3) t.rect(x + 2, y + oy - 1, 1, 11, escura), t.rect(x, y + oy + 4, 6, 1, escura);
    }
    // Portão: tábuas novas, grade de ferro no Salão Real, porta azul com arco dourado no Castelo Real
    t.elipse(80, 60 + oy, 14, 9, escura);
    t.rect(66, 60 + oy, 28, 36, escura);
    const Cor porta = branca ? hex("#2e4a8a") : hex("#5a4030");
    t.rect(68, 62 + oy, 24, 34, porta);
    t.elipse(80, 62 + oy, 12, 7, porta);
    for (int x = 71; x < 92; x += 4) t.rect(x, 58 + oy, 1, 38, clarear(porta, -0.25f));
    t.rect(79, 58 + oy, 2, 38, clarear(porta, -0.35f));
    if (n == 3) for (int y = 64; y < 94; y += 6) t.rect(68, y + oy, 24, 1, hex("#3a3a42"));
    if (branca) {
        t.rect(66, 58 + oy, 28, 1, ouro);
        t.px(76, 78 + oy, ouro), t.px(83, 78 + oy, ouro);
        for (int x = 16; x < 144; x += 8) t.px(x + 2, 28 + oy, ouro);  // pontas douradas nas ameias
    }
    // O que sobrou da ruína: musgo e entulho só na Torre de Menagem
    if (n == 2) {
        t.salpicar(r, 70, hex("#4a5440"), 0, 30 + oy, 159, 95 + oy);
        for (int k = 0; k < 6; ++k) {
            std::uniform_int_distribution<int> px(110, 155), py(98, 108);
            t.elipse(px(r), py(r) + oy, 3, 2, k % 2 ? pedra : clara);
        }
    } else {
        t.salpicar(r, 40, clarear(pedra, -0.08f), 0, 30 + oy, 159, 95 + oy);
    }
    // Degraus de entrada
    t.rect(62, 96 + oy, 36, 3, clara);
    t.rect(58, 99 + oy, 44, 3, pedra);
    t.contornar(CONTORNO);
    return t;
}

// Formas do escudo numa grade de 20×24 (desenhada com 1 px de margem, em 22×26)
bool dentroEscudo(const std::string& forma, int x, int y) {
    const float cx = 9.5f, dx = std::abs(x - cx);
    if (forma == "redondo") return y < 12 || (x - cx) * (x - cx) + (y - 12.0f) * (y - 12.0f) <= 10.2f * 10.2f;
    if (forma == "pontudo") {
        if (y < 5) return (x - cx) * (x - cx) + (y - 5.0f) * (y - 5.0f) * 4.0f <= 10.5f * 10.5f;
        return dx <= 10.0f * (1.0f - (y - 5) / 19.5f) + 0.5f;
    }
    if (forma == "quadrado") return y < 19 || dx <= 10.0f - (y - 18) * 1.6f;
    // Clássico: reto em cima e lados que se curvam até a ponta
    if (y < 11) return true;
    const float k = (y - 10) / 13.5f;
    return dx <= 10.0f * std::sqrt(std::max(0.0f, 1.0f - k * k)) + 0.4f;
}

// Em que parte do campo cai o pixel (false = cor 1, true = cor 2)
bool segundaCor(const std::string& div, int x, int y, int w, int h) {
    if (div == "partido") return x >= w / 2;
    if (div == "cortado") return y >= h / 2;
    if (div == "esquartelado") return (x >= w / 2) != (y >= h / 2);
    if (div == "banda") return std::abs(x - y * static_cast<float>(w) / h) <= w / 6.0f;
    if (div == "chefe") return y < h * 3 / 10;
    return false;
}

Img mascaraEscudo(const std::string& forma, const std::string& div, bool b) {
    Img t(22, 26);
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 20; ++x)
            if (dentroEscudo(forma, x, y) && segundaCor(div, x, y, 20, 24) == b) t.px(x + 1, y + 1, hex("#ffffff"));
    return t;
}

// Contorno escuro, luz no alto à esquerda e sombra embaixo à direita (por cima das cores)
Img bordaEscudo(const std::string& forma) {
    Img t(22, 26);
    auto dentro = [&](int x, int y) { return x >= 0 && y >= 0 && x < 20 && y < 24 && dentroEscudo(forma, x, y); };
    for (int y = -1; y <= 24; ++y)
        for (int x = -1; x <= 20; ++x) {
            if (!dentro(x, y)) {
                if (dentro(x - 1, y) || dentro(x + 1, y) || dentro(x, y - 1) || dentro(x, y + 1)) t.px(x + 1, y + 1, CONTORNO);
                continue;
            }
            if (!dentro(x - 1, y) || !dentro(x, y - 1)) t.px(x + 1, y + 1, hex("#ffffff", 70));
            else if (!dentro(x + 1, y) || !dentro(x, y + 1)) t.px(x + 1, y + 1, hex("#000000", 80));
        }
    return t;
}

// Pano de estandarte 14×22: retângulo com rabo de andorinha embaixo
bool dentroPano(int x, int y) { return y < 18 || std::abs(x - 6.5f) >= (y - 17) * 1.6f + 0.5f; }

Img mascaraPano(const std::string& div, bool b) {
    Img t(14, 22);
    for (int y = 0; y < 22; ++y)
        for (int x = 0; x < 14; ++x)
            if (dentroPano(x, y) && segundaCor(div, x, y, 14, 22) == b) t.px(x, y, hex("#ffffff"));
    return t;
}

Img bordaPano() {
    Img t(14, 22);
    for (int y = 0; y < 22; ++y)
        for (int x = 0; x < 14; ++x) {
            if (!dentroPano(x, y)) continue;
            const bool beira = x == 0 || x == 13 || y == 0 || !dentroPano(x, y + 1) || !dentroPano(x - 1, y) || !dentroPano(x + 1, y);
            if (beira) t.px(x, y, CONTORNO);
            else if (y == 1) t.px(x, y, hex("#ffffff", 60));
            else if (x % 4 == 2 && y > 3) t.px(x, y, hex("#000000", 35));  // dobras do tecido
        }
    return t;
}

// Mastro com a trave de onde o pano pende e a ponta dourada (o pano é desenhado à parte, tingido)
Img mastro() {
    Img t(18, 38);
    t.rect(1, 2, 1, 36, hex("#4a3a2a"));
    t.rect(1, 3, 16, 1, hex("#5a4632"));
    t.px(1, 1, hex("#d8b048"));
    t.px(16, 2, hex("#d8b048"));
    t.contornar(CONTORNO);
    return t;
}

// Símbolos 11×11 em branco (tingidos com a cor do símbolo)
Img simbolo(const std::string& id) {
    Img t(11, 11);
    const Cor b = hex("#ffffff");
    if (id == "coroa") {
        t.rect(1, 7, 9, 3, b);
        for (const int x : {1, 5, 9}) t.rect(x, 3, 1, 4, b), t.px(x, 2, b);
        t.rect(2, 5, 2, 2, b), t.rect(7, 5, 2, 2, b);
    } else if (id == "leao") {
        t.rect(3, 4, 5, 4, b);           // corpo de pé
        t.rect(4, 1, 4, 3, b);           // cabeça e juba
        t.px(8, 2, b);                   // focinho
        t.rect(2, 1, 2, 3, b);           // juba atrás
        t.rect(7, 4, 2, 1, b), t.px(9, 3, b);  // pata erguida
        t.rect(3, 8, 1, 3, b), t.rect(6, 8, 1, 3, b);  // pernas
        t.linha(2, 7, 0, 4, b), t.px(0, 3, b);         // rabo
    } else if (id == "dragao") {
        t.rect(3, 5, 5, 3, b);            // corpo
        t.rect(7, 3, 2, 3, b), t.rect(8, 2, 3, 2, b);  // pescoço e cabeça
        t.linha(3, 5, 0, 1, b), t.linha(4, 5, 2, 1, b), t.rect(0, 1, 3, 1, b);  // asa
        t.linha(3, 7, 0, 9, b), t.px(0, 10, b);         // cauda
        t.px(4, 8, b), t.px(7, 8, b), t.px(4, 9, b), t.px(7, 9, b);  // patas
    } else if (id == "chama") {
        // Língua do meio, duas menores dos lados e a base larga
        static const int linhas[11][2] = {{5, 5}, {4, 5}, {4, 6}, {3, 6}, {2, 7}, {2, 8}, {1, 8}, {1, 9}, {1, 9}, {2, 8}, {3, 7}};
        for (int y = 0; y < 11; ++y) t.rect(linhas[y][0], y, linhas[y][1] - linhas[y][0] + 1, 1, b);
        t.px(1, 3, b), t.px(1, 4, b), t.px(9, 2, b), t.px(9, 3, b), t.px(8, 4, b);
        t.px(5, 7, TRANSP), t.px(4, 8, TRANSP), t.px(5, 8, TRANSP), t.px(6, 8, TRANSP);  // o miolo vazado
    } else if (id == "arvore") {
        t.elipse(5, 4, 4, 4, b);
        t.rect(4, 7, 3, 4, b);
        t.rect(2, 10, 7, 1, b);
    } else if (id == "espada") {
        t.rect(5, 0, 1, 7, b);
        t.rect(2, 7, 7, 1, b);   // guarda
        t.rect(5, 8, 1, 2, b);   // punho
        t.px(5, 10, b), t.px(4, 10, b), t.px(6, 10, b);
        t.rect(4, 1, 3, 5, b);   // lâmina larga
    } else if (id == "torre") {
        t.rect(2, 3, 7, 8, b);
        for (const int x : {1, 4, 7}) t.rect(x, 1, 2, 2, b);
        t.rect(1, 3, 9, 1, b);
        t.rect(4, 7, 3, 4, TRANSP);  // porta
        t.px(5, 5, TRANSP);           // seteira
    } else {  // lua crescente
        t.elipse(5, 5, 5, 5, b);
        for (int y = 0; y < 11; ++y)
            for (int x = 0; x < 11; ++x)
                if ((x - 7.5f) * (x - 7.5f) + (y - 4.0f) * (y - 4.0f) <= 4.2f * 4.2f) t.px(x, y, TRANSP);
    }
    return t;
}

void fase16(Lista& l) {
    for (int n = 1; n <= 4; ++n) l.emplace_back(std::format("castelo_n{}", n), castelo(n));
    const char* formas[] = {"classico", "redondo", "pontudo", "quadrado"};
    const char* divisoes[] = {"pleno", "partido", "cortado", "esquartelado", "banda", "chefe"};
    for (const char* f : formas) {
        l.emplace_back(std::format("escudo_{}_borda", f), bordaEscudo(f));
        for (const char* d : divisoes) {
            l.emplace_back(std::format("escudo_{}_{}_a", f, d), mascaraEscudo(f, d, false));
            l.emplace_back(std::format("escudo_{}_{}_b", f, d), mascaraEscudo(f, d, true));
        }
    }
    for (const char* d : divisoes) {
        l.emplace_back(std::format("pano_{}_a", d), mascaraPano(d, false));
        l.emplace_back(std::format("pano_{}_b", d), mascaraPano(d, true));
    }
    l.emplace_back("pano_borda", bordaPano());
    l.emplace_back("estandarte_mastro", mastro());
    for (const char* s : {"coroa", "leao", "dragao", "chama", "arvore", "espada", "torre", "lua"}) l.emplace_back(std::format("simbolo_{}", s), simbolo(s));
}
// ---------- 1.16 e 1.17: as criaturas novas e os chefes dos atos (2 quadros, virados para a direita) ----------

// Arqueiro espectral: vulto de capuz violeta que flutua, olhos ciano e um arco velho
Img arqueiroEspectral(int q) {
    Img t(16, 22);
    const int b = q;  // flutua 1 px
    const Cor manto = hex("#3a2e5a"), mantoC = hex("#54447e");
    t.elipse(7, 12 - b, 5, 6, manto);  // corpo
    t.rect(3, 12 - b, 9, 5, manto);
    for (int i = 0; i < 5; ++i) t.rect(3 + i * 2, 17 - b, 1, 3 - (i + q) % 2, manto);  // fiapos
    t.elipse(7, 5 - b, 4, 4, mantoC);  // capuz
    t.elipse(8, 6 - b, 2, 2, hex("#140f20"));
    t.px(8, 6 - b, hex("#a0f0ff"));
    t.px(10, 6 - b, hex("#a0f0ff"));
    t.rect(9, 10 - b, 4, 2, mantoC);   // braço
    t.linha(13, 4 - b, 15, 10 - b, hex("#8a6a3a"));  // arco
    t.linha(15, 10 - b, 13, 16 - b, hex("#8a6a3a"));
    t.linha(13, 4 - b, 13, 16 - b, hex("#c8c0e0"));  // corda
    if (q == 0) t.linha(9, 10, 15, 10, hex("#d8d0f0"));  // flecha na corda
    t.contornar(hex("#0a080c"));
    return t;
}

// Lobo da matilha cinzenta: menor e mais magro que o lobo corrompido, pelo de cinza e olho vermelho
Img loboMatilha(int q) {
    Img t(18, 14);
    const Cor pelo = hex("#6a6a72"), escuro = hex("#3e3e46");
    t.elipse(8, 8, 6, 3, pelo);                // corpo
    t.rect(4, 5, 8, 1, hex("#8a8a94"));        // dorso claro
    t.elipse(14, 6, 3, 2, pelo);               // cabeça
    t.rect(16, 6, 2, 2, escuro);               // focinho
    t.px(14, 5, hex("#e05040"));               // olho
    t.rect(13, 2, 1, 3, escuro);               // orelhas
    t.rect(15, 3, 1, 2, escuro);
    t.linha(2, 7, 0, 4 + q, pelo);             // rabo
    const int p = q ? 1 : -1;
    for (const int x : {3, 6, 10, 13}) t.rect(x + (x % 2 ? p : -p), 10, 2, 3, escuro);  // patas
    std::mt19937 r(6600 + q);
    t.salpicar(r, 8, hex("#9a948a"));  // cinza no pelo
    t.contornar(CONTORNO);
    return t;
}

// Conjurador de ossos: túnica azul-escura, crânio no capuz e cajado com uma luz azul
Img conjuradorOssos(int q) {
    Img t(16, 24);
    const Cor manto = hex("#22344a"), mantoC = hex("#34506a"), osso = hex("#c8c0a8");
    t.rect(4, 9, 8, 13, manto);                // túnica
    t.rect(3, 16, 10, 6, manto);
    for (int x = 3; x < 13; x += 2) t.px(x, 22 + (x / 2 + q) % 2, manto);  // barra rasgada
    t.rect(7, 10, 1, 11, mantoC);
    t.rect(4, 14, 8, 1, osso);                 // cinto de ossos
    t.elipse(8, 5, 4, 4, mantoC);              // capuz
    t.elipse(9, 6, 2, 2, osso);                // crânio
    t.px(8, 6, hex("#70c8ff"));
    t.px(10, 6, hex("#70c8ff"));
    t.rect(13, 4, 1, 19, hex("#5a4630"));      // cajado
    t.elipse(13, 2, 2, 2, osso);
    t.px(13, 2, q ? hex("#c8f0ff") : hex("#70c8ff"));  // a luz pulsa
    t.rect(11, 11 + q, 2, 2, osso);            // mão
    t.contornar(CONTORNO);
    return t;
}

// Ossada rastejante: meio esqueleto que se arrasta pelos braços
Img ossada(int q) {
    Img t(16, 12);
    const Cor osso = hex("#c8c0a8"), sombraO = hex("#8a8270");
    t.rect(3, 6, 7, 1, osso);                  // espinha
    for (int x = 4; x < 10; x += 2) t.rect(x, 4, 1, 5, osso);  // costelas
    t.linha(10, 8, 14 + q, 11, osso);          // braços que puxam
    t.linha(9, 8, 11 - q, 11, sombraO);
    t.linha(3, 7, 0, 9 + q, sombraO);          // a perna que sobrou
    t.elipse(12, 5, 3, 3, osso);               // crânio
    t.rect(11, 8, 4, 1, sombraO);              // mandíbula
    t.px(12, 4, hex("#1a1414"));
    t.px(14, 4, hex("#e04030"));
    t.contornar(CONTORNO);
    return t;
}

// Cuspidora de cristal: aranha grande com cristais azuis nas costas e a boca brilhando
Img cuspidora(int q) {
    Img t(22, 16);
    const Cor corpo = hex("#24303c"), perna = hex("#161e26");
    for (int i = 0; i < 4; ++i) {
        const int y = 6 + i * 2, d = (i + q) % 2;
        t.linha(8, y, 1 + d, y + 3 - d, perna);
        t.linha(14, y, 21 - d, y + 3 - d, perna);
    }
    t.elipse(11, 10, 6, 5, corpo);              // abdômen inchado
    t.elipse(11, 4, 3, 2, hex("#34404e"));      // cabeça
    t.px(10, 3, hex("#8af0ff"));
    t.px(12, 3, hex("#8af0ff"));
    t.px(11, 2, q ? hex("#ffffff") : hex("#c8f0ff"));  // a boca que cospe
    t.rect(8, 7, 2, 3, hex("#6ac8f0"));         // cristais
    t.px(8, 6, hex("#c8f0ff"));
    t.rect(13, 9, 2, 4, hex("#6ac8f0"));
    t.px(13, 8, hex("#c8f0ff"));
    t.rect(10, 11, 1, 2, hex("#8ad8ff"));
    t.contornar(hex("#0a080c"));
    return t;
}

// Aranha do enxame: pequena, marrom-avermelhada, olhos alaranjados
Img enxame(int q) {
    Img t(14, 10);
    const Cor corpo = hex("#4a2a22"), perna = hex("#2a1812");
    for (int i = 0; i < 3; ++i) {
        const int y = 3 + i * 2, d = (i + q) % 2;
        t.linha(5, y, 1 + d, y + 2 - d, perna);
        t.linha(8, y, 12 - d, y + 2 - d, perna);
    }
    t.elipse(7, 6, 3, 3, corpo);
    t.elipse(7, 2, 2, 1, hex("#5a362c"));
    t.px(6, 2, hex("#ffa040"));
    t.px(8, 2, hex("#ffa040"));
    t.px(6, 6, hex("#6a3a2a"));
    t.contornar(hex("#0a080c"));
    return t;
}

// A Sacerdotisa das Cinzas: manto cinza com brasa na barra, chifres no capuz e a chama erguida na mão
Img sacerdotisa(int q) {
    std::mt19937 r(6700 + q);
    Img t(28, 38);
    const Cor manto = hex("#4a4048"), mantoC = hex("#6a5e66"), brasa = hex("#e06a20"), chama = hex("#ffb040");
    t.rect(8, 12, 12, 24, manto);               // manto até o chão
    t.rect(6, 22, 16, 14, manto);
    for (int x = 6; x < 22; x += 2) t.px(x, 36 + (x / 2 + q) % 2, manto);  // barra queimada
    t.salpicar(r, 20, hex("#2e282c"), 6, 12, 22, 36);
    t.rect(6, 34, 16, 1, brasa);
    t.rect(13, 14, 2, 20, brasa);
    t.rect(8, 12, 12, 2, mantoC);               // ombros
    const int a = q;  // os braços sobem e descem
    t.rect(5, 15 + a, 3, 9, manto);             // braço de trás
    t.rect(19, 13 - a, 3, 8, manto);            // braço erguido
    t.rect(20, 11 - a, 2, 2, hex("#c8b8a8"));   // mão
    t.elipse(21, 7 - a, 2, 3, brasa);           // a chama na mão
    t.elipse(21, 7 - a, 1, 1, chama);
    t.linha(10, 3, 8, 0, hex("#2a2024"));       // chifres
    t.linha(18, 3, 20, 0, hex("#2a2024"));
    t.elipse(14, 7, 5, 6, mantoC);              // capuz
    t.elipse(15, 8, 3, 3, hex("#1a1214"));      // rosto na sombra
    t.px(14, 8, chama);
    t.px(17, 8, chama);
    t.contornar(hex("#0a080c"));
    return t;
}

// Varek, o Herdeiro Esquecido: armadura negra rachada de brasa, coroa de ouro e a espada em chamas
Img varek(int q) {
    std::mt19937 r(6800 + q);
    Img t(32, 40);
    const Cor placa = hex("#2a2428"), placaC = hex("#463c42"), brasa = hex("#ff7a20"), ouro = hex("#d0a040"), capa = hex("#3a1010");
    t.rect(5, 12, 22, 19, capa);                // capa
    for (int x = 5; x < 27; x += 3) t.px(x, 31 + (x / 3 + q) % 3, capa);
    t.rect(9, 11, 14, 16, placa);               // couraça
    t.rect(9, 11, 14, 2, placaC);
    t.rect(10, 27, 5, 11 - q, placa);           // pernas
    t.rect(17, 27, 5, 10 + q, placa);
    t.salpicar(r, 20, hex("#1a1418"), 9, 11, 23, 37);
    t.linha(11, 14, 14, 22, brasa);             // rachaduras em brasa
    t.linha(20, 13, 18, 20, brasa);
    t.elipse(16, 18, 2, 2, brasa);
    t.px(16, 18, hex("#ffd070"));
    t.elipse(16, 7, 5, 5, placa);               // elmo
    t.rect(13, 7, 7, 2, hex("#ff9030"));        // fresta em chama
    t.rect(11, 2, 10, 2, ouro);                 // coroa
    for (const int x : {11, 14, 17, 20}) t.rect(x, 0, 1, 2, ouro), t.px(x, 0, hex("#ffd070"));
    t.linha(25, 8 + q, 30, 34, hex("#ffb040")); // espada em chamas
    t.linha(26, 8 + q, 31, 34, brasa);
    t.rect(23, 15 + q, 6, 2, ouro);
    t.contornar(hex("#0a080c"));
    return t;
}

void criaturasDosAtos(Lista& l) {
    const std::pair<const char*, Img (*)(int)> criaturas[] = {
        {"arqueiro_espectral", arqueiroEspectral}, {"matilha", loboMatilha}, {"conjurador_ossos", conjuradorOssos}, {"ossada", ossada},
        {"cuspidora", cuspidora}, {"enxame", enxame}, {"sacerdotisa_cinzas", sacerdotisa}, {"varek", varek}};
    for (const auto& [id, f] : criaturas)
        for (int q = 0; q < 2; ++q) l.emplace_back(std::format("inimigo_{}_{}", id, q), f(q));
    // 1.33: poses dos chefes, numa tela maior (a arma erguida não cabe na do passo); a arte vem de Assets/Arte
    const std::pair<const char*, Img> chefes[] = {
        {"cavaleiro_caido", inimigoCavaleiro(0)}, {"golem_cinzas", golem(0, false)}, {"sacerdotisa_cinzas", sacerdotisa(0)}, {"varek", varek(0)}};
    for (const auto& [id, base] : chefes)
        for (const char* pose : {"arma", "golpe", "abalo", "joelhos", "caido"}) {
            Img t(48, 52);
            t.colar(base, (t.w - base.w) / 2, t.h - base.h);
            l.emplace_back(std::format("inimigo_{}_{}", id, pose), std::move(t));
        }
    // 1.35: o mesmo para as criaturas comuns (com o quadro do passo)
    const std::pair<const char*, Img> comuns[] = {
        {"sombra", inimigoSombra(0)}, {"lobo", inimigoLobo(0)}, {"esqueleto", inimigoEsqueleto(0)}, {"aranha", aranha(0)},
        {"arqueiro_espectral", arqueiroEspectral(0)}, {"matilha", loboMatilha(0)}, {"conjurador_ossos", conjuradorOssos(0)},
        {"ossada", ossada(0)}, {"cuspidora", cuspidora(0)}, {"enxame", enxame(0)}};
    for (const auto& [id, base] : comuns)
        for (const char* pose : {"passo", "arma", "golpe", "abalo", "caido"}) {
            Img t(28, 28);
            t.colar(base, (t.w - base.w) / 2, t.h - base.h);
            l.emplace_back(std::format("inimigo_{}_{}", id, pose), std::move(t));
        }
}

// ---------- 1.20: estilos (Pântano das Cinzas, Torre do Selo e Coroa Eterna) ----------
// "<estilo>_<nome>" entra no lugar de "<nome>" na região do estilo (ou no vilarejo da Coroa Eterna)

// Pântano: musgo encharcado, com poças escuras entre os tufos
Img musgoBrejo(int v) {
    std::mt19937 r(3100 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#2e3c28"));
    t.salpicar(r, 44, hex("#263220"));
    t.salpicar(r, 24, hex("#3c4c2e"));
    std::uniform_int_distribution<int> d(0, 15);
    for (int k = 0; k < 3; ++k) {  // poças
        const int x = d(r), y = d(r);
        t.rect(x, y, 2, 1, hex("#1e2824"));
        t.px(x, y, hex("#35443e"));
    }
    if (v == 1) t.salpicar(r, 5, hex("#6a6838"));    // capim seco
    if (v == 3) t.px(d(r), d(r), hex("#b0a878"));    // cogumelo pálido
    return t;
}

// Pântano: trilha de turfa preta e úmida
Img turfa(int v) {
    std::mt19937 r(3200 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#3a3128"));
    t.salpicar(r, 34, hex("#2e2720"));
    t.salpicar(r, 12, hex("#463c30"));
    std::uniform_int_distribution<int> d(1, 14);
    for (int k = 0; k < 2 + v % 2; ++k) {  // gravetos afundados
        const int x = d(r), y = d(r);
        t.rect(x, y, 3, 1, hex("#54452f"));
    }
    if (v % 2 == 0) t.elipse(4 + v * 2, 10, 2, 1, hex("#262c2a"));  // água na pegada
    return t;
}

// Pântano: margem de lodo com raízes e tocos de junco
Img margemLodo(int v) {
    std::mt19937 r(3300 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#3a3a2a"));
    t.salpicar(r, 30, hex("#30301f"));
    t.salpicar(r, 14, hex("#4a4a32"));
    std::uniform_int_distribution<int> d(0, 15);
    for (int k = 0; k < 4; ++k) {  // tocos de junco
        const int x = d(r), y = 3 + d(r) % 11;
        t.px(x, y, hex("#5a6a34"));
        t.px(x, y + 1, hex("#3e4a26"));
    }
    t.linha(v * 3, 12, v * 3 + 6, 14, hex("#2a2418"));  // raiz
    return t;
}

// Pântano: água parada, verde-escura, com lentilha-d'água boiando
Img aguaBrejo(int v) {
    std::mt19937 r(3400);  // mesma base em todos os quadros: só as ondas andam
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#1f2c26"));
    t.salpicar(r, 22, hex("#1a241f"));
    t.salpicar(r, 10, hex("#3e5a2c"));  // lentilha-d'água
    for (int k = 0; k < 3; ++k) {
        const int y = (k * 5 + 2) % 16;
        const int x = (k * 6 + v * 2) % 16;
        for (int i = 0; i < 3; ++i) t.px((x + i) % 16, y, hex("#30443a"));
    }
    return t;
}

// Pântano: lajes antigas meio afundadas no lodo
Img lajesAfundadas(int v) {
    std::mt19937 r(3500 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#33362a"));
    std::uniform_int_distribution<int> falta(0, 9), tom(-6, 6);
    for (int fy = 0; fy < 2; ++fy)
        for (int fx = -1; fx < 2; ++fx) {
            const int x = fx * 9 + (fy % 2) * 4, y = fy * 8;
            if (falta(r) < 2) continue;  // laje sumida no lodo
            const Cor base = clarear(hex("#555a4a"), tom(r) / 100.0f);
            t.rect(x + 1, y + 1, 8, 6, base);
            t.rect(x + 1, y + 1, 8, 1, clarear(base, 0.1f));
            t.rect(x + 1, y + 6, 8, 1, clarear(base, -0.18f));
        }
    t.salpicar(r, 14, hex("#45542e"));  // musgo
    return t;
}

// Pântano: salgueiro morto com barba-de-velho pendurada (v = 2: tronco seco, sem copa)
Img salgueiroBrejo(int v) {
    std::mt19937 r(3600 + v);
    Img t(32, 48);
    t.linha(9, 47, 14, 43, hex("#2a2620"));  // raízes de mangue
    t.linha(22, 47, 18, 43, hex("#2a2620"));
    t.linha(5, 46, 13, 44, hex("#2a2620"));
    t.linha(26, 46, 19, 45, hex("#2a2620"));
    for (int y = 46; y >= 20; --y) {
        const float k = (46 - y) / 26.0f;
        const int larg = static_cast<int>(6 - k * 3.0f);
        const int x = 13 + static_cast<int>(std::sin(y * 0.2f + v * 2) * 1.5f);
        t.rect(x, y, larg, 1, hex("#3a3630"));
        t.px(x, y, hex("#28251f"));
        if (larg > 2) t.px(x + larg - 1, y, hex("#4c473c"));
    }
    const float base = -std::numbers::pi_v<float> / 2;
    galho(t, r, 15, 22, base - 0.5f, 10, 2, 2);
    galho(t, r, 16, 22, base + 0.55f, 10, 2, 2);
    galho(t, r, 15, 28, base - 1.1f, 7, 1, 1);
    if (v < 2) {
        // Copa rala e caída, verde-oliva
        const std::pair<int, int> tufos[] = {{10, 12}, {21, 12}, {15, 7}, {6, 17}, {25, 17}};
        const Cor tons[] = {hex("#26321f"), hex("#324028"), hex("#3e4e30")};
        for (int c = 0; c < 3; ++c)
            for (const auto& [x, y] : tufos) t.elipse(x, y - c, 5 - c, 3 - c / 2, tons[c]);
    }
    // Barba-de-velho: fios pendurados dos galhos
    std::uniform_int_distribution<int> dx(4, 27), comp(5, 12);
    for (int k = 0; k < (v < 2 ? 11 : 6); ++k) {
        const int x = dx(r), y0 = 10 + (k % 4) * 3, c = comp(r);
        for (int y = y0; y < y0 + c && y < 40; ++y) t.px(x + ((y - y0) / 4) % 2, y, y % 3 ? hex("#5a6448") : hex("#6c7656"));
    }
    t.contornar(CONTORNO);
    return t;
}

// Pântano: toco podre com cogumelos
Img tocoBrejo() {
    Img t(16, 16);
    t.rect(4, 8, 8, 6, hex("#3a332a"));
    t.rect(4, 8, 1, 6, hex("#28231d"));
    t.elipse(8, 8, 4, 2, hex("#54483a"));
    t.elipse(8, 8, 2, 1, hex("#2e281f"));  // miolo podre
    t.elipse(12, 11, 2, 1, hex("#c0a880"));  // cogumelos
    t.px(12, 12, hex("#e0d0b0"));
    t.elipse(4, 12, 1, 1, hex("#a89070"));
    t.linha(2, 14, 5, 13, hex("#2a2620"));
    t.contornar(CONTORNO);
    return t;
}

// Pântano: touceira de junco com as espigas marrons (taboa)
Img junco(int v) {
    std::mt19937 r(3700 + v);
    Img t(16, 16);
    std::uniform_int_distribution<int> d(-5, 5);
    for (int k = 0; k < 8; ++k) {
        const int topo = 2 + std::abs(d(r)) / 2, x = 8 + d(r);
        t.linha(8 + (x - 8) / 3, 15, x, topo, k % 2 ? hex("#4e5e30") : hex("#3c4a26"));
        if (k % 3 == v) t.rect(x, topo, 1, 3, hex("#6a4a2a")), t.px(x, topo - 1, hex("#4e5e30"));  // espiga
    }
    return t;
}

// Pântano: pedra coberta de limo, com fungos
Img pedraBrejo(int v) {
    std::mt19937 r(3800 + v);
    Img t(16, 16);
    if (v == 0) {
        t.elipse(8, 10, 6, 4, hex("#4c5046"));
        t.elipse(7, 8, 4, 3, hex("#5e6356"));
    } else {
        t.elipse(6, 11, 5, 3, hex("#4c5046"));
        t.elipse(11, 9, 4, 4, hex("#555a4c"));
        t.elipse(10, 8, 2, 2, hex("#666b5c"));
    }
    t.salpicar(r, 14, hex("#4a5a30"), 1, 4, 15, 9);  // limo por cima
    t.px(4 + v * 6, 12, hex("#c8b890"));              // fungo
    t.px(5 + v * 6, 12, hex("#b0a078"));
    t.rect(2, 14, 12, 1, hex("#2e3028"));             // linha d'água
    t.contornar(CONTORNO);
    return t;
}

// Torre do Selo: lajes de pedra violeta-escura com runas apagadas
Img pisoSelo(int v) {
    std::mt19937 r(3900 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#26222e"));  // juntas
    std::uniform_int_distribution<int> tom(-5, 5);
    for (int fy = 0; fy < 2; ++fy)
        for (int fx = 0; fx < 2; ++fx) {
            const Cor base = clarear(hex("#3e3848"), tom(r) / 100.0f);
            t.rect(fx * 8 + 1, fy * 8 + 1, 7, 7, base);
            t.rect(fx * 8 + 1, fy * 8 + 1, 7, 1, clarear(base, 0.1f));
        }
    if (v == 1 || v == 3) {  // runa gravada
        const Cor runa = hex("#7a5aa8");
        t.linha(4, 3, 4, 7, runa);
        t.linha(3, 4, 6, 6, runa);
        if (v == 3) t.linha(11, 10, 13, 13, runa), t.px(12, 10, runa);
    }
    t.salpicar(r, 6, hex("#1e1a26"));  // rachaduras
    return t;
}

// Torre do Selo: blocos grandes de pedra escura com uma runa acesa
Img paredeSelo(int v) {
    std::mt19937 r(4000 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#221e28"));
    for (int fy = 0; fy < 3; ++fy)
        for (int fx = -1; fx < 2; ++fx) {
            const int x = fx * 10 + (fy % 2) * 5, y = fy * 5;
            t.rect(x + 1, y + 1, 9, 4, hex("#3a3444"));
            t.rect(x + 1, y + 1, 9, 1, hex("#4a4456"));
        }
    if (v == 2) t.rect(7, 6, 2, 3, hex("#9a70e0")), t.px(7, 7, hex("#d0b8ff"));  // runa acesa
    t.salpicar(r, 5, hex("#2c2834"));
    t.rect(0, 14, 16, 2, hex("#18151c"));  // sombra na base
    return t;
}

// Torre do Selo: braseiro de pedra com a chama violeta do selo
Img tochaSelo(int q) {
    Img t(8, 20);
    t.rect(3, 10, 2, 10, hex("#3a3444"));
    t.rect(3, 10, 1, 10, hex("#4a4456"));
    t.rect(1, 8, 6, 3, hex("#2a2632"));  // braseiro
    t.rect(1, 8, 6, 1, hex("#4a4456"));
    const int h = 5 + (q == 1 ? 1 : 0), dx = q == 2 ? 1 : 0;
    t.elipse(4, 8 - h / 2, 2, h / 2, hex("#6a3aa8"));
    t.elipse(4 + dx, 7 - h / 2, 1, h / 2, hex("#a070f0"));
    t.px(4 + dx, 6, hex("#e0d0ff"));
    t.px(4 - dx, 7, hex("#e0d0ff"));
    t.px(4 + dx, 1 + q, hex("#5030a0"));
    t.contornar(CONTORNO);
    return t;
}

// Coroa Eterna: grama viva e clara, salpicada de flores
Img gramaCoroa(int v) {
    std::mt19937 r(4100 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#4e8a3e"));
    t.salpicar(r, 36, hex("#447a36"));
    t.salpicar(r, 24, hex("#5e9c48"));
    std::uniform_int_distribution<int> d(0, 15);
    static const char* flores[] = {"#f4ecd8", "#f0b0d0", "#f4d870", "#b0d0f8"};
    for (int k = 0; k < 2 + v % 2; ++k) t.px(d(r), d(r), hex(flores[(k + v) % 4]));
    return t;
}

// Coroa Eterna: caminho de terra clara e batida
Img terraCoroa(int v) {
    std::mt19937 r(4200 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#9a7e5a"));
    t.salpicar(r, 28, hex("#8a7050"));
    t.salpicar(r, 16, hex("#ac9068"));
    std::uniform_int_distribution<int> d(1, 14);
    for (int k = 0; k < 2; ++k) t.px(d(r), d(r), hex("#c8b490"));
    return t;
}

// Coroa Eterna: água limpa e azul, com brilhos
Img aguaCoroa(int v) {
    std::mt19937 r(4300);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#3a86a8"));
    t.salpicar(r, 20, hex("#347898"));
    for (int k = 0; k < 4; ++k) {
        const int y = (k * 4 + 1) % 16, x = (k * 7 + v * 3) % 16;
        for (int i = 0; i < 3; ++i) t.px((x + i) % 16, y, hex("#5aa8c8"));
        t.px((x + 1) % 16, (y + 15) % 16, hex("#d8f4ff"));
    }
    return t;
}

// Coroa Eterna: calçada de mármore claro com filetes dourados
Img calcadaCoroa(int v) {
    std::mt19937 r(4400 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#a89868"));  // juntas douradas
    std::uniform_int_distribution<int> tom(-4, 4);
    for (int fy = 0; fy < 4; ++fy)
        for (int fx = -1; fx < 3; ++fx) {
            const int x = fx * 6 + (fy % 2) * 3, y = fy * 4;
            const Cor base = clarear(hex("#c4beb0"), tom(r) / 100.0f);
            t.rect(x + 1, y + 1, 5, 3, base);
            t.rect(x + 1, y + 1, 5, 1, clarear(base, 0.08f));
        }
    if (v == 2) t.px(8, 8, hex("#f0d070"));
    return t;
}

// Coroa Eterna: muro de pedra branca com friso de ouro
Img muroCoroa(int v) {
    std::mt19937 r(4500 + v);
    Img t(16, 16);
    t.rect(0, 0, 16, 16, hex("#a8a296"));
    for (int fy = 0; fy < 4; ++fy)
        for (int fx = -1; fx < 3; ++fx) {
            const int x = fx * 7 + (fy % 2) * 3, y = fy * 4;
            t.rect(x + 1, y + 1, 6, 3, hex("#c6c0b2"));
            t.rect(x + 1, y + 1, 6, 1, hex("#e8e2d6"));
        }
    t.rect(0, 0, 16, 1, hex("#d0a848"));  // friso dourado
    t.salpicar(r, 3, hex("#c0b8a8"));
    t.rect(0, 14, 16, 2, hex("#7a7468"));
    return t;
}

// Coroa Eterna: cristal vivo brotando entre as pedras da rua
Img cristalCoroa() {
    Img t(20, 30);
    t.elipse(10, 28, 8, 2, hex("#000000", 70));
    t.elipse(10, 26, 7, 3, hex("#8a8478"));  // pedras rachadas da base
    t.elipse(9, 25, 4, 2, hex("#a8a294"));
    auto ponta = [&](int cx, int base, int alto, int meia) {
        for (int y = 0; y < alto; ++y) {
            const int m = std::max(1, meia - (alto - y < meia * 2 ? (meia * 2 - (alto - y)) / 2 : 0));
            const int yy = base - alto + y;
            const int mm = y < 3 ? std::min(m, y / 2 + 1) : m;
            t.rect(cx - mm, yy, mm * 2, 1, y % 3 ? hex("#6ac8f0") : hex("#8ad8ff"));
        }
        t.rect(cx - 1, base - alto + 2, 1, alto - 4, hex("#e0f8ff"));
    };
    ponta(10, 25, 22, 3);  // o maior, no meio
    ponta(5, 26, 12, 2);
    ponta(15, 26, 14, 2);
    t.contornar(hex("#1a3a5a"));
    return t;
}

void estilos(Lista& l) {
    // Pântano das Cinzas
    Img (*pantano[])(int) = {musgoBrejo, turfa, margemLodo, aguaBrejo, lajesAfundadas};
    for (int t = 0; t < 5; ++t)
        for (int v = 0; v < 16; ++v) l.emplace_back(std::format("pantano_terreno_{}_{}", t, v), pantano[t](v % 4));
    for (int v = 0; v < 3; ++v) l.emplace_back(std::format("pantano_arvore_morta_{}", v), salgueiroBrejo(v));
    l.emplace_back("pantano_toco", tocoBrejo());
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("pantano_arbusto_{}", v), junco(v));
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("pantano_rocha_{}", v), pedraBrejo(v));
    // Torre do Selo
    for (int v = 0; v < 16; ++v) l.emplace_back(std::format("selo_terreno_4_{}", v), pisoSelo(v % 4));
    for (int v = 0; v < 16; ++v) l.emplace_back(std::format("selo_terreno_5_{}", v), paredeSelo(v % 4));
    for (int q = 0; q < 3; ++q) l.emplace_back(std::format("selo_tocha_{}", q), tochaSelo(q));
    // Coroa Eterna (a lama vira calçada no Reino Renascido, então não tem versão própria)
    const std::pair<int, Img (*)(int)> coroa[] = {{0, gramaCoroa}, {1, terraCoroa}, {3, aguaCoroa}, {4, calcadaCoroa}, {5, muroCoroa}};
    for (const auto& [t, f] : coroa)
        for (int v = 0; v < 16; ++v) l.emplace_back(std::format("coroa_terreno_{}_{}", t, v), f(v % 4));
    l.emplace_back("coroa_cristal", cristalCoroa());
}

// ---------- 1.22: Valdren, etapa 3 (casas dos moradores, praça, castelo e o píer) ----------

// Casa de cada morador: o barraco de sobreviventes com o ofício de quem mora nele (mesmo tamanho e base do barraco)
// 0 Bram (ferreiro), 1 Edda (taverneira), 2 Maelis (guardiã dos túmulos), 3 Oswin (velho guarda), 4 Tilda (camponesa)
Img casaMorador(int quem) {
    std::mt19937 r(3050 + quem);
    Img t(48, 44);
    t.elipse(24, 42, 22, 2, hex("#000000", 90));
    const Cor parede[] = {hex("#3a3330"), hex("#4a3a2a"), hex("#36323a"), hex("#423a30"), hex("#4a4030")};
    tabuasVerticais(t, 4, 24, 40, 18, parede[quem], r);
    t.rect(4, 40, 40, 2, hex("#2a221c"));
    // Telhado: ardósia (Bram), palha (Edda e Tilda), tábua escura com pano roxo (Maelis), tábua com remendo (Oswin)
    const Cor telhado[] = {hex("#3a3a42"), hex("#6a5a34"), hex("#2e2a32"), hex("#4a3c30"), hex("#76663c")};
    for (int y = 0; y < 16; ++y) {
        const int rec = (16 - y) / 2;
        for (int x = rec; x < 48 - rec; ++x) {
            Cor c = telhado[quem];
            if (quem == 0 && (x + (y / 3) * 2) % 5 == 0) c = clarear(c, -0.2f);   // fileiras de ardósia
            if ((quem == 1 || quem == 4) && (x * 3 + y) % 7 == 0) c = clarear(c, 0.12f);  // fios de palha
            if (quem == 3 && (x + y / 3) % 6 == 0) c = hex("#2e2620");
            t.px(x, 10 + y, c);
        }
    }
    t.linha(2, 26, 46, 24, hex("#2a221c"));
    t.rect(20, 30, 8, 12, hex("#120e0c"));  // porta
    t.rect(34, 30, 5, 4, hex("#2a2016"));    // janela
    t.rect(35, 31, 3, 2, hex("#c08a40"));    // um resto de luz lá dentro
    switch (quem) {
    case 0:  // chaminé de pedra com brasa, bigorna ao lado
        t.rect(36, 2, 6, 14, hex("#55524e"));
        t.rect(36, 2, 6, 1, hex("#6a6660"));
        t.px(38, 1, hex("#e07030"));
        t.rect(5, 36, 8, 3, hex("#3a3a40"));
        t.rect(7, 39, 4, 3, hex("#2a2a30"));
        t.rect(5, 36, 8, 1, hex("#6a6a72"));
        break;
    case 1:  // barris na frente e a placa com a caneca
        for (int i = 0; i < 2; ++i) {
            t.rect(6 + i * 7, 33, 6, 8, hex("#6a4a2a"));
            t.rect(6 + i * 7, 35, 6, 1, hex("#3a3a3a"));
            t.rect(6 + i * 7, 39, 6, 1, hex("#3a3a3a"));
        }
        t.rect(30, 24, 10, 6, hex("#5a3e22"));
        t.rect(33, 25, 4, 4, hex("#d0b060"));
        break;
    case 2:  // pano roxo no telhado, vela na janela, pá encostada
        t.rect(10, 13, 14, 7, hex("#4a2a5a"));
        t.rect(10, 13, 14, 1, hex("#6a4a7a"));
        t.rect(35, 31, 3, 2, hex("#e0d090"));
        t.linha(42, 26, 44, 41, hex("#5a4632"));
        t.rect(42, 39, 4, 3, hex("#6a6a72"));
        break;
    case 3:  // escudo velho na parede e uma lança encostada
        t.elipse(12, 31, 4, 5, hex("#5a2a24"));
        t.elipse(12, 31, 2, 3, hex("#b09050"));
        t.linha(44, 18, 45, 41, hex("#6a5a44"));
        t.px(44, 17, hex("#a0a0a8"));
        t.px(44, 16, hex("#c0c0c8"));
        break;
    case 4:  // feixes de ervas pendurados e uma cesta de nabos
        for (int i = 0; i < 4; ++i) t.rect(8 + i * 3, 27, 2, 4, hex("#5a7a3a"));
        t.elipse(10, 39, 5, 3, hex("#7a5a34"));
        t.px(8, 37, hex("#e0c0d0")), t.px(11, 37, hex("#e0c0d0")), t.px(13, 38, hex("#d0b0c0"));
        break;
    }
    t.salpicar(r, 26, hex("#3a5230"), 4, 10, 43, 41);  // musgo
    t.contornar(CONTORNO);
    return t;
}

// Banca do mercador: toldo de pano listrado, desbotado, e caixotes de mercadoria
Img banca() {
    std::mt19937 r(3110);
    Img t(40, 34);
    t.elipse(20, 32, 18, 2, hex("#000000", 80));
    t.rect(4, 8, 2, 24, hex("#4a3a2a"));  // postes
    t.rect(34, 8, 2, 24, hex("#4a3a2a"));
    for (int x = 2; x < 38; ++x)
        for (int y = 4; y < 12; ++y) t.px(x, y + (x % 4 == 0 ? 1 : 0), (x / 5) % 2 ? hex("#8a3a30") : hex("#b8a888"));
    t.rect(3, 20, 34, 3, hex("#5a4430"));  // balcão
    t.rect(3, 20, 34, 1, hex("#6a5438"));
    t.rect(6, 23, 28, 8, hex("#3e3024"));
    for (int i = 0; i < 3; ++i) t.rect(8 + i * 9, 15, 7, 5, hex("#6a5034"));  // caixotes
    t.px(10, 14, hex("#c05030")), t.px(12, 14, hex("#d0a040")), t.px(19, 14, hex("#6a8a3a")), t.px(28, 14, hex("#a06030"));
    t.salpicar(r, 8, hex("#3a3028"), 6, 23, 34, 31);
    t.contornar(CONTORNO);
    return t;
}

// Banco de madeira gasto
Img banco() {
    Img t(24, 14);
    t.elipse(12, 12, 11, 2, hex("#000000", 70));
    t.rect(2, 4, 20, 3, hex("#6a5034"));
    t.rect(2, 4, 20, 1, hex("#7a6040"));
    t.rect(2, 1, 20, 2, hex("#5a4430"));  // encosto
    t.rect(3, 7, 2, 5, hex("#3e3024"));
    t.rect(19, 7, 2, 5, hex("#3e3024"));
    t.px(12, 5, hex("#4a3828"));
    t.contornar(CONTORNO);
    return t;
}

// Carroça parada, com uma roda e sacos
Img carroca() {
    Img t(34, 24);
    t.elipse(17, 22, 15, 2, hex("#000000", 80));
    t.rect(4, 8, 24, 8, hex("#5a4430"));
    t.rect(4, 8, 24, 1, hex("#6a5438"));
    for (int x = 4; x < 28; x += 4) t.rect(x, 8, 1, 8, hex("#3e3024"));
    t.elipse(10, 6, 4, 3, hex("#a89870"));  // sacos
    t.elipse(17, 6, 4, 3, hex("#988860"));
    t.linha(28, 13, 33, 16, hex("#4a3a2a"));  // varal
    t.elipse(9, 17, 4, 4, hex("#3a2e22"));     // roda
    t.elipse(9, 17, 2, 2, hex("#5a4632"));
    t.px(9, 17, hex("#2a2018"));
    t.contornar(CONTORNO);
    return t;
}

// Mural de avisos: tábua com papéis presos
Img mural() {
    Img t(22, 30);
    t.elipse(11, 28, 9, 2, hex("#000000", 70));
    t.rect(3, 6, 2, 22, hex("#4a3a2a"));
    t.rect(17, 6, 2, 22, hex("#4a3a2a"));
    t.rect(1, 4, 20, 13, hex("#5a4430"));
    t.rect(1, 4, 20, 1, hex("#6a5438"));
    t.rect(0, 2, 22, 2, hex("#3e3024"));  // telhadinho
    t.rect(3, 6, 5, 6, hex("#d8ccb0"));
    t.rect(10, 7, 4, 5, hex("#c8bca0"));
    t.rect(15, 6, 4, 4, hex("#e0d4b8"));
    t.px(5, 6, hex("#8a2a20")), t.px(12, 7, hex("#8a2a20"));
    t.contornar(CONTORNO);
    return t;
}

// Braseiro de pedra na entrada do castelo (q = quadro do fogo)
Img braseiro(int q) {
    Img t(16, 24);
    t.elipse(8, 22, 6, 2, hex("#000000", 80));
    t.rect(6, 12, 4, 10, hex("#55524e"));  // pé
    t.rect(6, 12, 1, 10, hex("#6a6660"));
    t.rect(5, 20, 6, 2, hex("#45423e"));
    t.elipse(8, 11, 6, 2, hex("#4a4744"));  // bacia
    t.rect(2, 10, 12, 2, hex("#5f5c57"));
    const int alt = 6 + (q == 1 ? 2 : 0), dx = q == 2 ? 1 : 0;
    t.elipse(8, 9 - alt / 2, 4, alt / 2, hex("#c04a1c"));
    t.elipse(8 + dx, 8 - alt / 2, 2, alt / 2, hex("#f0882c"));
    t.px(8 - dx, 7, hex("#ffd27a"));
    t.px(8 + dx, 6 - alt / 2, hex("#ffd27a"));
    t.contornar(CONTORNO);
    return t;
}

// Píer de tábuas sobre o lago (2 tiles de largura, 3 de comprimento), visto de cima
Img pier() {
    std::mt19937 r(3150);
    Img t(32, 48);
    std::uniform_int_distribution<int> tom(-6, 6);
    for (int y = 0; y < 46; y += 4) {
        const Cor c = clarear(hex("#6a5236"), tom(r) / 100.0f);
        t.rect(1, y, 30, 3, c);
        t.rect(1, y, 30, 1, clarear(c, 0.08f));
        t.rect(1, y + 3, 30, 1, hex("#2a2016"));
        if (y % 12 == 4) t.px(8 + tom(r), y + 1, hex("#3e2e1e"));
    }
    for (const int x : {0, 29})
        for (const int y : {2, 22, 42}) t.rect(x, y, 3, 5, hex("#3e3024"));  // estacas
    t.rect(3, 46, 26, 2, hex("#1c2a30", 160));  // sombra na água
    return t;
}

Img barril() {
    Img t(12, 16);
    t.elipse(6, 14, 5, 1, hex("#000000", 70));
    t.rect(1, 3, 10, 11, hex("#6a4a2a"));
    t.rect(0, 5, 12, 7, hex("#6a4a2a"));
    t.rect(0, 5, 12, 1, hex("#3a3a3a"));
    t.rect(0, 10, 12, 1, hex("#3a3a3a"));
    t.elipse(6, 3, 5, 1, hex("#7a5a36"));
    t.contornar(CONTORNO);
    return t;
}

Img caixote() {
    Img t(14, 14);
    t.elipse(7, 12, 6, 1, hex("#000000", 70));
    t.rect(1, 3, 12, 9, hex("#6a5034"));
    t.rect(1, 3, 12, 1, hex("#7a6040"));
    t.linha(1, 4, 12, 11, hex("#4a3824"));
    t.linha(12, 4, 1, 11, hex("#4a3824"));
    t.contornar(CONTORNO);
    return t;
}

// Pilha de lenha
Img lenha() {
    Img t(24, 16);
    t.elipse(12, 14, 11, 2, hex("#000000", 70));
    for (int f = 0; f < 3; ++f)
        for (int i = 0; i < 4 - f; ++i) {
            const int cx = 4 + i * 5 + f * 2, cy = 11 - f * 4;
            t.elipse(cx, cy, 2, 2, hex("#5a4430"));
            t.px(cx, cy, hex("#a08060"));
        }
    t.contornar(CONTORNO);
    return t;
}

void valdrenEtapa3(Lista& l) {
    const char* moradores[] = {"bram", "edda", "maelis", "oswin", "tilda"};
    for (int i = 0; i < 5; ++i) l.emplace_back(std::format("barraco_{}", moradores[i]), casaMorador(i));
    l.emplace_back("banca", banca());
    l.emplace_back("banco", banco());
    l.emplace_back("carroca", carroca());
    l.emplace_back("mural", mural());
    for (int q = 0; q < 3; ++q) l.emplace_back(std::format("braseiro_{}", q), braseiro(q));
    l.emplace_back("pier", pier());
    l.emplace_back("barril", barril());
    l.emplace_back("caixote", caixote());
    l.emplace_back("lenha", lenha());
}

// ---------- 1.23: Valdren, etapa 4 (árvores variadas e a cena: capim, flores, cogumelos, troncos, poças, horta velha) ----------

// Pinheiro escuro em camadas (v muda a altura e a inclinação)
Img pinheiro(int v) {
    std::mt19937 r(4600 + v);
    Img t(32, 48);
    t.rect(15, 38, 3, 10, hex("#3a2f28"));  // tronco
    t.px(15, 47, hex("#2a221d"));
    const Cor tons[] = {hex("#16301e"), hex("#1e3c26"), hex("#28482e")};
    const int topo = 4 + v * 3;
    for (int camada = 0; camada < 4; ++camada) {
        const int y0 = topo + camada * 8, larg = 5 + camada * 3;
        for (int y = 0; y < 11; ++y) {
            const int meia = larg * y / 10;
            t.rect(16 - meia + (v == 1 ? (y % 3 == 0) : 0), y0 + y, meia * 2 + 1, 1, tons[y < 4 ? 2 : y < 8 ? 1 : 0]);
        }
    }
    t.salpicar(r, 18, hex("#345a38"), 4, topo, 28, 40);
    t.contornar(CONTORNO);
    return t;
}

// Árvore de copa redonda em cores de outono (vermelho e laranja apagados)
Img arvoreOutono() {
    std::mt19937 r(4610);
    Img t(32, 48);
    for (int y = 47; y >= 24; --y) t.rect(14 + static_cast<int>(std::sin(y * 0.3f)), y, 4, 1, hex("#3a2f28"));
    const std::pair<int, int> tufos[] = {{16, 15}, {10, 19}, {22, 19}, {13, 10}, {20, 10}, {16, 6}};
    const Cor tons[] = {hex("#5a2418"), hex("#7a3420"), hex("#94482a"), hex("#a86234")};
    for (int c = 0; c < 4; ++c)
        for (const auto& [x, y] : tufos) t.elipse(x - c / 2, y - c, 5 - c, 4 - c, tons[c]);
    t.salpicar(r, 24, hex("#b8783c"), 4, 0, 28, 22);
    t.contornar(CONTORNO);
    return t;
}

// Tronco caído com musgo
Img troncoCaido() {
    std::mt19937 r(4620);
    Img t(32, 16);
    t.elipse(16, 13, 14, 2, hex("#000000", 70));
    t.rect(3, 6, 26, 6, hex("#4a3a2c"));
    t.rect(3, 6, 26, 1, hex("#5a4a36"));
    t.rect(3, 11, 26, 1, hex("#2e241c"));
    t.elipse(28, 9, 2, 3, hex("#7a6448"));  // ponta cortada
    t.elipse(28, 9, 1, 1, hex("#5a4632"));
    t.linha(8, 6, 6, 2, hex("#3a2f28"));    // galho quebrado
    t.salpicar(r, 16, hex("#3e5a30"), 3, 6, 26, 8);
    t.contornar(CONTORNO);
    return t;
}

// Touceira de capim alto
Img capim(int v) {
    std::mt19937 r(4630 + v);
    Img t(16, 16);
    std::uniform_int_distribution<int> d(-6, 6), alt(4, 9);
    for (int k = 0; k < 9; ++k) {
        const int x = 8 + d(r) / 2, topo = 15 - alt(r), dx = d(r) / 3;
        t.linha(x, 15, x + dx, topo, k % 3 == 0 ? hex("#5a6a34") : k % 3 == 1 ? hex("#3e5a2c") : hex("#6a7a3c"));
    }
    if (v == 1) t.px(6, 6, hex("#a8a060")), t.px(10, 5, hex("#a8a060"));  // espigas
    return t;
}

// Florzinhas no chão (v: brancas e amarelas, ou roxas e rosadas)
Img flores(int v) {
    std::mt19937 r(4640 + v);
    Img t(12, 10);
    const Cor a = v == 0 ? hex("#e8e0c8") : hex("#a080c0"), b = v == 0 ? hex("#e0c060") : hex("#d890a8");
    std::uniform_int_distribution<int> dx(1, 10), dy(2, 8);
    for (int k = 0; k < 6; ++k) {
        const int x = dx(r), y = dy(r);
        t.px(x, y + 1, hex("#3e5a2c"));
        t.px(x, y, k % 2 ? a : b);
    }
    return t;
}

// Cogumelos pálidos
Img cogumelos() {
    Img t(12, 10);
    const std::pair<int, int> pes[] = {{3, 7}, {7, 8}, {9, 6}};
    for (const auto& [x, y] : pes) {
        t.rect(x, y - 1, 1, 2, hex("#d8cca8"));        // pé
        t.rect(x - 2, y - 2, 5, 1, hex("#6a4a32"));    // a sombra embaixo do chapéu
        t.rect(x - 2, y - 3, 5, 1, hex("#b88a5a"));    // chapéu
        t.rect(x - 1, y - 4, 3, 1, hex("#d0a070"));
        t.px(x - 1, y - 4, hex("#e8d0a8"));
    }
    return t;
}

// Poça d'água rasa no caminho (rente ao chão)
Img poca() {
    Img t(24, 12);
    t.elipse(12, 6, 10, 4, hex("#2a3a44", 200));
    t.elipse(11, 5, 7, 2, hex("#3a4e5a", 210));
    t.px(8, 4, hex("#7a8e98")), t.px(9, 4, hex("#6a7e88"));
    return t;
}

// Machado num cepo e um serrote encostado (perto das oficinas)
Img ferramentas() {
    Img t(18, 18);
    t.elipse(9, 16, 7, 2, hex("#000000", 70));
    t.rect(3, 10, 10, 6, hex("#5a4632"));  // cepo
    t.elipse(8, 10, 5, 2, hex("#7a6448"));
    t.linha(8, 10, 12, 2, hex("#6a5034"));  // cabo do machado
    t.rect(11, 1, 4, 3, hex("#8a8a92"));
    t.px(14, 2, hex("#c0c0c8"));
    t.linha(15, 6, 16, 16, hex("#6a6a72"));  // serrote
    t.linha(16, 6, 17, 15, hex("#8a8a92"));
    t.contornar(CONTORNO);
    return t;
}

// Horta abandonada: sulcos tomados de mato, estacas tortas (rente ao chão não: tem altura das plantas)
Img hortaVelha() {
    std::mt19937 r(4650);
    Img t(48, 32);
    t.rect(1, 4, 46, 27, hex("#4a3e30"));
    for (int s = 0; s < 6; ++s) {
        const int y = 6 + s * 4;
        t.rect(2, y, 44, 2, hex("#3a3026"));
        for (int x = 3; x < 45; x += 3) t.px(x + s % 2, y - 1, (x + s) % 4 == 0 ? hex("#6a7a3c") : hex("#4a5a2c"));
    }
    t.salpicar(r, 40, hex("#5a6a34"), 1, 4, 46, 30);  // mato
    for (const int x : {2, 45}) t.rect(x, 1, 1, 6, hex("#5a4632"));  // estacas
    t.linha(2, 2, 12, 3, hex("#6a5a44"));  // barbante caído
    return t;
}

// Espantalho velho
Img espantalho() {
    Img t(18, 30);
    t.elipse(9, 28, 6, 2, hex("#000000", 70));
    t.rect(8, 8, 2, 20, hex("#5a4632"));    // poste
    t.rect(1, 11, 16, 2, hex("#5a4632"));   // braços
    t.rect(4, 12, 10, 9, hex("#6a4a3a"));   // camisa
    t.rect(4, 12, 10, 1, hex("#7a5a46"));
    t.elipse(9, 6, 3, 3, hex("#b09a68"));   // cabeça de saco
    t.rect(4, 1, 10, 2, hex("#3a3028"));    // chapéu
    t.rect(6, 0, 6, 1, hex("#3a3028"));
    t.px(8, 6, hex("#2a2018")), t.px(10, 6, hex("#2a2018"));
    t.px(2, 13, hex("#b09a68")), t.px(15, 13, hex("#b09a68"));  // palha nas mangas
    t.contornar(CONTORNO);
    return t;
}

void valdrenEtapa4(Lista& l) {
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("pinheiro_{}", v), pinheiro(v));
    l.emplace_back("outono_0", arvoreOutono());
    l.emplace_back("tronco_caido", troncoCaido());
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("capim_{}", v), capim(v));
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("flores_{}", v), flores(v));
    l.emplace_back("cogumelos", cogumelos());
    l.emplace_back("poca", poca());
    l.emplace_back("ferramentas", ferramentas());
    l.emplace_back("horta_velha", hortaVelha());
    l.emplace_back("espantalho", espantalho());
}

// ---------- 1.26: Valdren, etapa 7 (o que muda com as eras: some o abandono, chegam jardins e cristais) ----------

// Carroça tombada da Queda: uma roda solta, tábuas quebradas (some no Despertar)
Img carrocaQuebrada() {
    std::mt19937 r(4700);
    Img t(34, 22);
    t.elipse(17, 20, 15, 2, hex("#000000", 70));
    for (int i = 0; i < 22; ++i) t.rect(5 + i, 9 + i / 6, 1, 7, (i % 4 == 0) ? hex("#3e3024") : hex("#4e3e2c"));  // caçamba inclinada
    t.linha(5, 9, 26, 12, hex("#5a4834"));
    t.linha(26, 13, 33, 18, hex("#4a3a2a"));  // varal quebrado no chão
    t.elipse(7, 17, 4, 4, hex("#2e241c"));    // roda presa
    t.elipse(7, 17, 2, 2, hex("#4a3a2a"));
    t.elipse(29, 8, 3, 3, hex("#3a2e22"));    // roda solta, deitada
    t.elipse(29, 8, 1, 1, hex("#5a4632"));
    t.salpicar(r, 10, hex("#3a4a2c"), 5, 9, 27, 16);  // musgo
    t.contornar(CONTORNO);
    return t;
}

// Canteiro de flores em caixa de madeira (chega no Reino Renascido)
Img canteiroFlores(int v) {
    std::mt19937 r(4710 + v);
    Img t(24, 16);
    t.elipse(12, 14, 11, 2, hex("#000000", 70));
    t.rect(1, 8, 22, 6, hex("#6a5034"));
    t.rect(1, 8, 22, 1, hex("#7a6040"));
    t.rect(2, 6, 20, 3, hex("#3a5a2c"));  // folhas
    const Cor cores[] = {v == 0 ? hex("#e06a6a") : hex("#c08ae0"), hex("#f0d060"), v == 0 ? hex("#f0f0e0") : hex("#e0a0c0")};
    std::uniform_int_distribution<int> dx(2, 21), dy(2, 6);
    for (int k = 0; k < 10; ++k) t.px(dx(r), dy(r), cores[k % 3]);
    t.contornar(CONTORNO);
    return t;
}

// Horta cuidada: canteiros alinhados com folhas verdes (no lugar da horta velha, no Reino Renascido)
Img hortaCuidada() {
    std::mt19937 r(4720);
    Img t(48, 32);
    t.rect(1, 4, 46, 27, hex("#5a4636"));
    for (int s = 0; s < 6; ++s) {
        const int y = 6 + s * 4;
        t.rect(2, y, 44, 2, hex("#4a3a2c"));
        for (int x = 4; x < 45; x += 4) {
            t.px(x, y - 1, hex("#5a8a3c"));
            t.px(x + 1, y - 2, hex("#6a9a44"));
            t.px(x - 1, y - 1, hex("#4a7a34"));
        }
    }
    for (const int x : {1, 46}) t.rect(x, 2, 1, 29, hex("#6a5438"));  // cerquinha
    t.rect(1, 2, 46, 1, hex("#6a5438"));
    t.salpicar(r, 6, hex("#d0a040"), 2, 4, 46, 30);  // um ou outro fruto
    return t;
}

// Poste de cristal da Alta Fantasia (a luz vem do enfeite)
Img posteCristal() {
    Img t(12, 30);
    t.elipse(6, 28, 4, 1, hex("#000000", 70));
    t.rect(5, 10, 2, 18, hex("#d8d0c0"));  // haste de pedra clara
    t.rect(4, 26, 4, 2, hex("#b8b0a0"));
    t.rect(3, 9, 6, 1, hex("#c8a848"));    // aro dourado
    for (int y = 0; y < 9; ++y) {          // o cristal
        const int m = y < 4 ? y / 2 + 1 : (9 - y) / 2 + 1;
        t.rect(6 - m, y, m * 2, 1, y % 2 ? hex("#8ad8ff") : hex("#bfeaff"));
    }
    t.px(5, 3, hex("#f0fcff"));
    t.contornar(hex("#1a3a5a"));
    return t;
}

void valdrenEtapa7(Lista& l) {
    l.emplace_back("carroca_quebrada", carrocaQuebrada());
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("canteiro_flores_{}", v), canteiroFlores(v));
    l.emplace_back("horta_cuidada", hortaCuidada());
    l.emplace_back("poste_cristal", posteCristal());
}

std::vector<std::pair<std::string, Img>> gerarTodos() {
    Lista l;
    const char* nomes[] = {"grama", "terra", "lama", "agua", "calcada", "muro"};
    Img (*tiles[])(int) = {grama, terra, lama, agua, calcada, muro};
    for (int t = 0; t < 6; ++t)
        for (int v = 0; v < 16; ++v) l.emplace_back(std::format("terreno_{}_{}", t, v), tiles[t](v % 4));  // 1.29: 16 = bloco de 4×4 na arte final
    (void)nomes;
    for (int v = 0; v < 3; ++v) l.emplace_back(std::format("arvore_morta_{}", v), arvoreMorta(v));
    l.emplace_back("toco", toco());
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("rocha_{}", v), rocha(v));
    l.emplace_back("bau", bau(false));
    l.emplace_back("bau_aberto", bau(true));
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("tumulo_{}", v), tumulo(v));
    for (int q = 0; q < 3; ++q) l.emplace_back(std::format("tocha_{}", q), tocha(q));
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("cerca_{}", v), cerca(v));
    for (int v = 0; v < 2; ++v) l.emplace_back(std::format("arbusto_{}", v), arbusto(v));
    l.emplace_back("poco", poco());
    for (int n = 1; n <= 4; ++n) l.emplace_back(std::format("casa_n{}", n), casa(n));
    l.emplace_back("castelo_ruina", casteloRuina());
    const char* dirs[] = {"baixo", "cima", "lado"};
    for (int d = 0; d < 3; ++d) {
        for (int q = 0; q < 4; ++q) l.emplace_back(std::format("heroi_{}_{}", dirs[d], q), heroi(d, q));
        for (int q = 0; q < 2; ++q) l.emplace_back(std::format("heroi_{}_golpe_{}", dirs[d], q), heroi(d, 4 + q));
    }
    for (int d = 0; d < 3; ++d) {  // 1.31: a herdeira usa o mesmo molde; a figura dela vem de Assets/Arte
        for (int q = 0; q < 4; ++q) l.emplace_back(std::format("heroina_{}_{}", dirs[d], q), heroi(d, q));
        for (int q = 0; q < 2; ++q) l.emplace_back(std::format("heroina_{}_golpe_{}", dirs[d], q), heroi(d, 4 + q));
        for (int q = 0; q < 2; ++q) l.emplace_back(std::format("heroina_{}_espada_{}", dirs[d], q), heroi(d, 4 + q, true));
    }
    const char* icones[] = {"icone_madeira", "icone_pedra", "icone_ouro"};
    for (int i = 0; i < 3; ++i) l.emplace_back(icones[i], icone(i));
    l.emplace_back("luz", luz());
    l.emplace_back("sombra", sombra());
    l.emplace_back("barraco", barraco());
    for (int q = 0; q < 4; ++q) l.emplace_back(std::format("fogueira_{}", q), fogueira(q));
    l.emplace_back("coracao_cheio", coracao(true));
    l.emplace_back("coracao_vazio", coracao(false));
    moradores(l);
    construcoesFase5(l);
    fase6(l);
    fase7(l);
    fase9(l);
    fase10(l);
    fase11(l);
    fase13(l);
    fase15(l);
    fase16(l);
    criaturasDosAtos(l);
    estilos(l);
    valdrenEtapa3(l);
    valdrenEtapa4(l);
    valdrenEtapa7(l);
    return l;
}

}
