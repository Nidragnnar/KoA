#include "Game/App/Contexto.h"

#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

#include <glm/common.hpp>
#include <SDL3/SDL_keyboard.h>
#include <nlohmann/json.hpp>

#include "Engine/Platform/FileSystem.h"
#include "Game/UI/Teclas.h"

namespace koa {

void desenharPainel(ke::Renderer2D& r, glm::vec2 p, glm::vec2 s) {
    p = glm::floor(p);
    s = glm::floor(s);
    r.retangulo(p + glm::vec2(-1, 3), s + glm::vec2(2, 1), {0.04f, 0.027f, 0.02f, 0.45f});  // sombra no chão
    r.retangulo(p, s, cor::painel);
    // Tábuas: uma emenda a cada 24 unidades e o veio mais claro logo acima dela
    for (float y = 21.0f; y < s.y - 6.0f; y += 24.0f) {
        r.retangulo(p + glm::vec2(2, y), {s.x - 4, 0.5f}, {0.196f, 0.143f, 0.114f, 1.0f});
        r.retangulo(p + glm::vec2(2, y + 0.5f), {s.x - 4, 0.5f}, {0.148f, 0.104f, 0.080f, 1.0f});
    }
    r.contorno(p - 1.0f, s + 2.0f, cor::carvao);
    r.contorno(p, s, cor::borda);
    r.contorno(p + 1.0f, s - 2.0f, cor::carvao);
    for (const glm::vec2 c : {p, glm::vec2{p.x + s.x - 3, p.y}, glm::vec2{p.x, p.y + s.y - 3}, p + s - 3.0f}) {
        r.retangulo(c - 2.0f, {7, 7}, cor::carvao);
        r.retangulo(c - 1.0f, {5, 5}, {0.54f, 0.38f, 0.16f, 1.0f});
        r.retangulo(c - 1.0f, {4, 4}, cor::ouro);
    }
}

float desenharTecla(ke::Renderer2D& r, const ke::BitmapFont& f, glm::vec2 p, const std::string& nome) {
    const float l = std::max(11.0f, f.largura(nome) + 6.0f);
    r.retangulo(p + glm::vec2(0, 1), {l, 11}, {0.61f, 0.55f, 0.44f, 1});
    r.retangulo(p, {l, 11}, cor::texto);
    f.desenhar(r, nome, p + glm::vec2(std::floor((l - f.largura(nome)) / 2 + 0.5f), 2), cor::carvao, false);
    return l;
}

glm::vec4 desenharRodape(ke::Renderer2D& r, const ke::BitmapFont& f, const std::string& texto, glm::vec2 c, bool fundo) {
    static const std::set<std::string> TECLAS = {"W/S", "A/D", "WASD", "Enter", "Esc", "E", "F", "J", "H", "K", "L", "C", "G", "N", "P", "Q", "R", "T", "U", "V", "Y"};
    static const std::set<std::string> MOUSE = {"mouse", "clique", "clique:", "roda", "setas", "<", ">"};  // o mouse serve em tudo: não precisa dizer
    struct Parte {
        std::vector<std::string> teclas;
        std::string nome;
    };
    std::vector<Parte> partes;
    for (size_t i = 0; i < texto.size();) {
        size_t fim = texto.find("   ", i);
        if (fim == std::string::npos) fim = texto.size();
        std::istringstream palavras(texto.substr(i, fim - i));
        i = fim;
        while (i < texto.size() && texto[i] == ' ') ++i;
        Parte p;
        bool inicio = true;
        for (std::string w; palavras >> w;) {
            if (inicio && TECLAS.contains(w)) p.teclas.push_back(w);
            else if (inicio && !p.teclas.empty() && (w == "ou" || MOUSE.contains(w))) continue;
            else inicio = false, p.nome += (p.nome.empty() ? "" : " ") + w;
        }
        if (!p.teclas.empty() && !p.nome.empty() && p.nome[0] >= 'a' && p.nome[0] <= 'z') p.nome[0] = static_cast<char>(p.nome[0] - 'a' + 'A');
        partes.push_back(std::move(p));
    }
    auto largura = [&](const Parte& p) {
        float l = static_cast<float>(f.largura(p.nome));
        for (const auto& t : p.teclas) l += std::max(11.0f, f.largura(t) + 6.0f) + 3.0f;
        return l;
    };
    float total = (partes.size() - 1.0f) * 12.0f;
    for (const Parte& p : partes) total += largura(p);
    float x = std::floor(c.x - total / 2);
    const float y = std::floor(c.y) - 6.0f;
    if (fundo) r.retangulo({x - 7, y - 3}, {total + 14, 18}, {cor::carvao.r, cor::carvao.g, cor::carvao.b, 0.86f});
    glm::vec4 fechar{0.0f};
    for (const Parte& p : partes) {
        const float x0 = x;
        for (const auto& t : p.teclas) x += desenharTecla(r, f, {x, y}, t) + 3.0f;
        f.desenhar(r, p.nome, {x, y + 2}, p.teclas.empty() ? cor::apagado : cor::texto);
        x += f.largura(p.nome);
        if (p.nome == "Fechar" || p.nome == "Voltar") fechar = {x0 - 5, y - 3, x - x0 + 10, 18};
        x += 12.0f;
    }
    return fechar;
}

ke::ColorGrade gradeDaEra(float e) {
    // Cinzas: verde fechado e sombrio (natureza engolindo ruínas) → Despertar → Renascido: quente → Alta Fantasia: vivo e luminoso
    static const ke::ColorGrade eras[4] = {
        {0.68f, 1.10f, -0.07f, {0.84f, 0.92f, 1.00f}, 0.62f},
        {0.97f, 1.05f, -0.01f, {0.98f, 0.98f, 0.98f}, 0.35f},
        {1.00f, 1.02f, 0.02f, {1.04f, 1.00f, 0.94f}, 0.22f},  // as cores da era já vêm dos sprites
        {1.10f, 1.04f, 0.04f, {1.05f, 1.02f, 0.98f}, 0.14f},
    };
    e = std::clamp(e, 0.0f, 3.0f);
    const int a = std::min(2, static_cast<int>(e));
    const float t = e - a;
    const ke::ColorGrade &x = eras[a], &y = eras[a + 1];
    return {std::lerp(x.saturacao, y.saturacao, t), std::lerp(x.contraste, y.contraste, t), std::lerp(x.brilho, y.brilho, t),
            glm::mix(x.tinta, y.tinta, t), std::lerp(x.vinheta, y.vinheta, t)};
}

void Contexto::carregarOpcoes() {
    const auto t = ke::fs::lerTexto(pastaUsuario / "config.json");
    if (!t) return;
    const auto j = nlohmann::json::parse(*t, nullptr, false);
    if (j.is_discarded()) return;
    opcoes.musica = std::clamp(j.value("musica", 6), 0, 10);
    opcoes.efeitos = std::clamp(j.value("efeitos", 8), 0, 10);
    opcoes.telaCheia = j.value("tela_cheia", false);
    opcoes.teclas = j.value("teclas", std::map<std::string, std::string>{});
    opcoes.textoGrande = j.value("texto_grande", false);
    opcoes.velocidadeTexto = std::clamp(j.value("velocidade_texto", 1), 0, 3);
}

void Contexto::salvarOpcoes() const {
    const nlohmann::json j = {{"musica", opcoes.musica},           {"efeitos", opcoes.efeitos}, {"tela_cheia", opcoes.telaCheia},
                              {"teclas", opcoes.teclas},           {"texto_grande", opcoes.textoGrande},
                              {"velocidade_texto", opcoes.velocidadeTexto}};
    ke::fs::gravarTextoSeguro(pastaUsuario / "config.json", j.dump(2));
}

void Contexto::aplicarOpcoes() {
    app.audio().definirVolumes(opcoes.musica / 10.0f * 0.9f, opcoes.efeitos / 10.0f);
    app.janela().definirTelaCheia(opcoes.telaCheia);
    // Fase 20: cada ação com a tecla escolhida (nome inválido ou reservado volta ao padrão)
    for (const AcaoTecla& a : ACOES_TECLAS) {
        SDL_Scancode t = a.padrao;
        if (const auto it = opcoes.teclas.find(a.id); it != opcoes.teclas.end())
            if (const SDL_Scancode s = SDL_GetScancodeFromName(it->second.c_str()); !teclaReservada(s)) t = s;
        app.input().mapear(a.id, t);
    }
}

float Opcoes::letrasPorSegundo() const {
    static const float v[] = {22.0f, 45.0f, 90.0f, 100000.0f};
    return v[std::clamp(velocidadeTexto, 0, 3)];
}

std::string agoraTexto() {
    const auto agora = std::chrono::zoned_time{std::chrono::current_zone(), std::chrono::system_clock::now()};
    return std::format("{:%d/%m/%Y %H:%M}", agora);
}

}
