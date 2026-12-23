#include "Game/Render/Animacao.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <glm/geometric.hpp>

namespace koa {

namespace {

constexpr float PI = 3.14159265f;

float ladoDe(Direcao d) { return d == Direcao::Esquerda ? -1.0f : d == Direcao::Direita ? 1.0f : 0.0f; }

// Sai rápido e volta devagar: 0 → 1 no primeiro quarto, 1 → 0 no resto
float bote(float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    return k < 0.25f ? k / 0.25f : 1.0f - (k - 0.25f) / 0.75f;
}

// Passos por segundo dos 2 quadros
float ritmo(const std::string& anima) { return anima == "pesado" ? 3.5f : anima == "quatro" ? 8.0f : 6.0f; }

}

std::array<glm::vec2, 4> cantosDaPose(const Pose& p, glm::vec2 pe, glm::vec2 tam) {
    // A altura anda de meio em meio ponto (1 pixel da tela), para o desenho não borrar
    const float h = std::round(tam.y * p.estica.y * 2.0f) / 2.0f, w = tam.x * p.estica.x;
    const float c = std::cos(p.giro), s = std::sin(p.giro);
    auto canto = [&](float x, float y) {
        x += h > 0.0f ? p.inclina * (-y / h) : 0.0f;
        const glm::vec2 q = pe + p.desloc + glm::vec2(x * c - y * s, x * s + y * c);
        return glm::vec2(std::round(q.x * 2.0f) / 2.0f, std::round(q.y * 2.0f) / 2.0f);
    };
    return {canto(-w / 2, -h), canto(w / 2, -h), canto(w / 2, 0.0f), canto(-w / 2, 0.0f)};
}

Pose poseParado(float tempo, float fase) {
    Pose p;
    p.estica.y = 1.0f + 0.022f * std::sin(tempo * 2.6f + fase);
    return p;
}

Direcao olharEmVolta(Direcao dir, float tempo, float fase) {
    // A cada 7 segundos, uma espiada para cada lado
    const float t = std::fmod(tempo + fase * 1.7f, 7.0f);
    if (t > 4.2f && t < 5.2f) return Direcao::Esquerda;
    if (t > 5.9f) return Direcao::Direita;
    return dir;
}

Pose poseAcao(const std::string& acao, Direcao dir, float tempo, float fase) {
    static const std::set<std::string> TRABALHO{"trabalhar", "lavrar", "capinar a horta velha", "cuidar dos túmulos", "colher cogumelos", "cozinhar", "buscar água"};
    static const std::set<std::string> CONVERSA{"conversar", "contar histórias", "vender", "servir sopa"};
    Pose p = poseParado(tempo, fase);
    if (TRABALHO.contains(acao)) {
        // Ergue devagar, bate rápido e descansa um instante
        const float t = std::fmod(tempo + fase, 1.3f) / 1.3f;
        const float ergue = t < 0.5f ? t / 0.5f : 0.0f, bate = t >= 0.5f ? bote((t - 0.5f) / 0.5f) : 0.0f;
        p.estica.y = 1.0f + 0.045f * ergue - 0.1f * bate;
        p.estica.x = 1.0f + 0.05f * bate;
        p.inclina = ladoDe(dir) * (5.0f * bate - 2.0f * ergue);
    } else if (CONVERSA.contains(acao)) {
        // Fala com o corpo: dois pulinhos e um balanço
        const float t = std::fmod(tempo + fase, 3.4f);
        if (t < 0.8f) p.desloc.y = -1.5f * std::abs(std::sin(t / 0.4f * PI));
        p.inclina = 1.2f * std::sin(tempo * 1.7f + fase);
    }
    return p;
}

Pose poseAnimal(const std::string& tipo, bool andando, float tempoAnim, float tempo, float fase) {
    Pose p;
    if (andando) {
        p.desloc.y = -0.8f * std::abs(std::sin(tempoAnim * 6.0f * PI));
        return p;
    }
    p = poseParado(tempo * (tipo == "vaca" ? 0.6f : 1.0f), fase);
    if (tipo == "galinha") {
        // Cisca: três bicadas e uma pausa
        const float t = std::fmod(tempo + fase, 3.0f);
        if (t < 1.2f) p.giro = 0.4f * std::max(0.0f, std::sin(t / 0.4f * PI * 2.0f));
    }
    return p;
}

Pose poseHeroi(const Jogador& j, float tempo) {
    if (j.vida <= 0) return {};  // a queda é da cena (poseQueda)
    Pose p;
    const float lado = ladoDe(j.dir);
    const glm::vec2 frente = j.dir == Direcao::Cima ? glm::vec2(0, -1) : j.dir == Direcao::Baixo ? glm::vec2(0, 1) : glm::vec2(lado, 0);
    if (j.esquiva > 0.0f) {  // abaixa e se joga para o lado do impulso
        const float f = std::sin(std::clamp(1.0f - j.esquiva / Jogador::DURACAO_ESQUIVA, 0.0f, 1.0f) * PI);
        p.estica = {1.0f + 0.14f * f, 1.0f - 0.2f * f};
        p.inclina = j.dirEsquiva.x * 6.0f * f;
    } else if (j.acao > 0.0f) {  // entra no golpe com o corpo (o carregado, mais)
        const float dur = j.atacando ? Jogador::DURACAO_ATAQUE : Jogador::DURACAO_ACAO;
        const float f = bote(1.0f - j.acao / dur) * (j.atacando && j.carregado ? 1.7f : 1.0f);
        p.desloc = frente * 2.0f * f;
        p.inclina = lado * 2.5f * f;
        p.estica.y = 1.0f - 0.04f * f;
    } else if (glm::dot(j.empurrao, j.empurrao) > 100.0f) {  // atingido: o corpo dobra com o tranco
        p.inclina = std::clamp(j.empurrao.x / 30.0f, -5.0f, 5.0f);
        p.estica.y = 0.94f;
    } else if (j.carga > 0.15f) {  // carregando: encolhe e treme quando está cheio
        const float c = std::min(1.0f, j.carga / Jogador::CARGA_CHEIA);
        p.estica = {1.0f + 0.05f * c, 1.0f - 0.07f * c};
        if (c >= 1.0f) p.desloc.x = std::sin(tempo * 50.0f) > 0.0f ? 0.5f : -0.5f;
    } else if (!j.andando) {
        p = poseParado(tempo, 0.0f);
    }
    return p;
}

Pose poseSoldado(const Soldado& s, float tempo, float fase) {
    Pose p;
    if (s.ataque > 0.0f) {
        const float f = bote(1.0f - s.ataque / Soldado::DURACAO_ATAQUE);
        p.desloc = s.mira * 4.0f * f;
        p.inclina = s.mira.x * 3.0f * f;
    } else if (!s.andando) {
        p = poseParado(tempo, fase);
    }
    if (s.piscar > 0.0f) p.estica.y *= 0.94f;
    return p;
}

int quadroInimigo(const Inimigo& i, const InimigoDef& d) { return i.andando && d.anima == "flutua" ? 1 : i.andando ? static_cast<int>(i.tempoAnim * ritmo(d.anima)) % 2 : 0; }

Pose poseInimigo(const Inimigo& i, const InimigoDef& d, float tempo, float fase) {
    const bool flutua = d.anima == "flutua", pesado = d.anima == "pesado", quatro = d.anima == "quatro";
    Pose p;
    if (i.rendido) {  // de joelhos, ofegante
        p.estica.y = 0.84f + 0.025f * std::sin(tempo * 4.5f);
        p.inclina = 1.5f;
        return p;
    }
    const float lado = ladoDe(i.dir);
    if (i.andando) {
        const float passo = i.tempoAnim * ritmo(d.anima) * PI, sobe = std::abs(std::sin(passo));
        if (quatro) p.desloc.y = -1.5f * sobe, p.giro = 0.07f * std::sin(passo);
        else if (pesado) p.desloc.y = -1.5f * sobe, p.inclina = 1.8f * std::sin(passo), p.estica.y = 1.0f - 0.03f * (1.0f - sobe);
        else if (!flutua) p.desloc.y = -1.0f * sobe, p.inclina = lado;
    } else if (!flutua) {
        p = poseParado(tempo * (pesado ? 0.7f : 1.0f), fase);
    }
    if (flutua) {
        p.desloc.y = -3.0f + 1.6f * std::sin(tempo * 2.4f + fase);
        p.estica.y = 1.0f + 0.03f * std::sin(tempo * 3.1f + fase);
        if (i.andando) p.inclina = lado * 2.0f;
    }

    const float forca = pesado ? 1.7f : 1.0f;
    if (i.preparo > 0.0f && d.golpe.preparo > 0.0f) {  // chefe: cresce e treme até o golpe em área cair
        const float k = std::clamp(1.0f - i.preparo / d.golpe.preparo, 0.0f, 1.0f);
        p.estica = {1.0f - 0.05f * k, 1.0f + 0.13f * k};
        p.desloc = {std::sin(tempo * 45.0f) > 0.0f ? 0.5f * k : -0.5f * k, -3.0f * k};
        p.inclina = 0.0f;
    } else if (i.ataque > 0.0f) {
        const float f = bote(1.0f - i.ataque / Inimigo::DURACAO_ATAQUE);
        if (i.pancada) {  // o golpe em área: desaba no chão
            p.estica = {1.0f + 0.16f * f, 1.0f - 0.2f * f};
            p.desloc = {0.0f, 0.0f};
        } else {  // o bote na direção do alvo (quem atira leva o tranco para trás)
            p.desloc += i.mira * 5.0f * forca * f;
            p.inclina += i.mira.x * 4.0f * forca * f;
            p.estica.y *= 1.0f - 0.07f * f;
            if (quatro) p.giro += (i.mira.x < 0.0f ? -0.16f : 0.16f) * f;
        }
    } else if (i.perseguindo && i.recarga > 0.0f && i.recarga < 0.22f) {  // arma o próximo bote
        const float k = 1.0f - i.recarga / 0.22f;
        p.desloc -= i.mira * 2.0f * forca * k;
        p.estica.y *= 1.0f - 0.06f * k;
    } else if (i.perseguindo && d.comportamento == "distancia" && i.recargaTiro > 0.0f && i.recargaTiro < 0.4f) {  // puxa o tiro
        const float k = 1.0f - i.recargaTiro / 0.4f;
        p.estica.y *= 1.0f + 0.07f * k;
        p.inclina -= lado * 3.0f * k;
    }
    if (i.dor > 0.0f) {  // levou um golpe: dobra para longe de quem bateu
        const float f = i.dor / Inimigo::DURACAO_DOR;
        p.inclina += (i.empurrao.x > 1.0f ? 1.0f : i.empurrao.x < -1.0f ? -1.0f : 0.0f) * 4.0f * f;
        p.estica = p.estica * glm::vec2(1.0f + 0.08f * f, 1.0f - 0.09f * f);
    }
    return p;
}

std::string poseDesenhada(const Inimigo& i, const InimigoDef& d, bool perto) {
    if (i.rendido) return "joelhos";
    if (d.chefe ? glm::dot(i.empurrao, i.empurrao) > 225.0f : i.dor > 0.0f) return "abalo";  // o chefe, só quando a postura quebra
    if (i.preparo > 0.0f) return "arma";
    if (i.ataque > 0.0f) return i.pancada || i.ataque < Inimigo::DURACAO_ATAQUE * 0.8f ? "golpe" : "arma";
    if (!i.perseguindo || !perto) return "";
    const bool atira = d.comportamento == "distancia" && i.recargaTiro > 0.0f && i.recargaTiro < 0.4f;
    return atira || (i.recarga > 0.0f && i.recarga < 0.22f) ? "arma" : "";
}

Pose poseDoQuadro(const Inimigo& i, const InimigoDef& d, const std::string& quadro, float tempo, float fase) {
    Pose p;
    if (quadro == "joelhos") {
        p.estica.y = 1.0f + 0.02f * std::sin(tempo * 4.5f);
    } else if (quadro == "arma" && i.preparo > 0.0f && d.golpe.preparo > 0.0f) {
        const float k = std::clamp(1.0f - i.preparo / d.golpe.preparo, 0.0f, 1.0f);
        p.estica.y = 1.0f + 0.05f * k;
        p.desloc.x = (std::sin(tempo * 45.0f) > 0.0f ? 0.5f : -0.5f) * k;
    } else if (quadro == "golpe") {
        const float f = bote(1.0f - i.ataque / Inimigo::DURACAO_ATAQUE);
        if (i.pancada) p.estica = {1.0f + 0.06f * f, 1.0f - 0.08f * f};
        else p.desloc = i.mira * (!d.chefe && d.comportamento == "distancia" ? 2.0f : 5.0f) * f;  // quem atira só leva o tranco
        if (!d.chefe && d.anima == "quatro") p.desloc.y -= 3.0f * f;  // o bote sai do chão
    } else if (quadro == "abalo" && !d.chefe) {
        const float f = i.dor / Inimigo::DURACAO_DOR;
        p.estica = {1.0f + 0.06f * f, 1.0f - 0.07f * f};
    }
    if (d.anima == "flutua") p.desloc.y += -3.0f + 1.6f * std::sin(tempo * 2.4f + fase);
    return p;
}

Pose poseQueda(const std::string& anima, float k, float lado, glm::vec2 tam) {
    k = std::clamp(k, 0.0f, 1.0f);
    Pose p;
    p.alfa = 1.0f - std::clamp((k - 0.55f) / 0.45f, 0.0f, 1.0f);
    if (anima == "flutua") {  // se desfaz no ar
        p.desloc.y = -3.0f - 12.0f * k;
        p.estica = {1.0f - 0.45f * k, 1.0f + 0.5f * k};
        p.alfa = 1.0f - k;
        return p;
    }
    if (anima == "quatro") {  // as patas cedem e o corpo arria (girar 90° o deixaria de pé sobre o focinho)
        const float arria = std::clamp(k / 0.3f, 0.0f, 1.0f);
        p.estica = {1.0f + 0.14f * arria, 1.0f - 0.5f * arria * arria};
        p.giro = lado * 0.12f * std::sin(arria * PI);
        return p;
    }
    if (anima == "pesado") {  // cai de joelhos e depois tomba
        const float joelho = std::clamp(k / 0.25f, 0.0f, 1.0f), tomba = std::clamp((k - 0.3f) / 0.25f, 0.0f, 1.0f);
        p.estica.y = 1.0f - 0.18f * joelho;
        p.giro = lado * PI / 2.0f * tomba * tomba;
    } else {
        const float tomba = std::clamp(k / 0.35f, 0.0f, 1.0f);
        p.giro = lado * PI / 2.0f * tomba * tomba;
    }
    // Deitado, o corpo fica sobre o chão, e não metade enterrado
    p.desloc.y = -std::abs(std::sin(p.giro)) * tam.x * 0.3f;
    return p;
}

}
