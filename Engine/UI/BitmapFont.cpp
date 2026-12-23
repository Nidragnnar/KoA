#include "Engine/UI/BitmapFont.h"

#include <algorithm>
#include <cmath>

#include <nlohmann/json.hpp>

#include "Engine/Core/Logger.h"
#include "Engine/Platform/FileSystem.h"
#include "Engine/Renderer/Renderer2D.h"

namespace ke {

std::u32string decodificarUtf8(std::string_view s) {
    std::u32string r;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        int extras;
        char32_t cp;
        if (c < 0x80) extras = 0, cp = c;
        else if ((c >> 5) == 0x6) extras = 1, cp = c & 0x1F;
        else if ((c >> 4) == 0xE) extras = 2, cp = c & 0x0F;
        else if ((c >> 3) == 0x1E) extras = 3, cp = c & 0x07;
        else extras = -1, cp = 0;
        bool valido = extras >= 0 && i + extras < s.size();
        for (int k = 1; valido && k <= extras; ++k) {
            const unsigned char cont = static_cast<unsigned char>(s[i + k]);
            if ((cont >> 6) != 0x2) valido = false;
            else cp = (cp << 6) | (cont & 0x3F);
        }
        if (!valido) {
            r.push_back(U'?');
            ++i;
            continue;
        }
        r.push_back(cp);
        i += extras + 1;
    }
    return r;
}

bool BitmapFont::carregar(const Texture* t, const std::filesystem::path& json) {
    const auto texto = fs::lerTexto(json);
    const auto j = texto ? nlohmann::json::parse(*texto, nullptr, false) : nlohmann::json();
    if (!t || !j.is_object() || !j.contains("letras") || !j.contains("larguras") || !j.contains("celula")) {
        log::erro("fonte não carregada: {}", json.string());
        return false;
    }
    textura_ = t;
    celL_ = j["celula"][0].get<int>();
    celA_ = j["celula"][1].get<int>();
    colunas_ = j.value("colunas", 16);
    base_ = j.value("base", celA_);
    larguras_ = j["larguras"].get<std::vector<int>>();
    indices_.clear();
    const std::u32string letras = decodificarUtf8(j["letras"].get<std::string>());
    for (size_t i = 0; i < letras.size() && i < larguras_.size(); ++i) indices_[letras[i]] = static_cast<int>(i);
    return true;
}

int BitmapFont::indice(char32_t c) const {
    if (const auto it = indices_.find(c); it != indices_.end()) return it->second;
    const auto it = indices_.find(U'?');
    return it != indices_.end() ? it->second : 0;
}

void BitmapFont::desenhar(Renderer2D& r, std::string_view utf8, glm::vec2 pos, glm::vec4 cor, bool sombra, int escala) const {
    if (!textura_) return;
    const float L = static_cast<float>(textura_->largura()), A = static_cast<float>(textura_->altura());
    const float px = 0.5f * escala;  // um pixel da letra, em unidades
    const std::u32string texto = decodificarUtf8(utf8);
    if (std::max({cor.r, cor.g, cor.b}) < 0.5f) sombra = false;  // letra escura em fundo claro: a sombra só borraria
    // O topo das maiúsculas fica 1 unidade abaixo de `pos` (a letra tem 10 pixels de altura)
    const glm::vec2 origem = glm::floor(pos * 2.0f) * 0.5f + glm::vec2(0.0f, 1.0f + (10 - base_) * px);
    for (int passada = sombra ? 0 : 1; passada < 2; ++passada) {
        glm::vec2 p = origem + (passada == 0 ? glm::vec2(px) : glm::vec2(0));
        const glm::vec4 c = passada == 0 ? glm::vec4(0.05f, 0.035f, 0.03f, cor.a * 0.85f) : cor;
        for (char32_t ch : texto) {
            const int i = indice(ch);
            if (ch != U' ') {
                const float u = (i % colunas_) * celL_ / L, v = (i / colunas_) * celA_ / A;
                r.quad(*textura_, p, {celL_ * px, celA_ * px}, {u, v, u + celL_ / L, v + celA_ / A}, c);
            }
            p.x += larguras_[i] * px;
        }
    }
}

void BitmapFont::desenharCentralizado(Renderer2D& r, std::string_view utf8, glm::vec2 c, glm::vec4 cor, bool sombra, int escala) const {
    desenhar(r, utf8, {std::floor(c.x - largura(utf8, escala) * 0.5f), c.y - 1.0f - 2.5f * escala}, cor, sombra, escala);
}

int BitmapFont::largura(std::string_view utf8, int escala) const {
    if (larguras_.empty()) return 0;
    int px = 0;
    for (char32_t ch : decodificarUtf8(utf8)) px += larguras_[indice(ch)];
    return (px * escala + 1) / 2;
}

}