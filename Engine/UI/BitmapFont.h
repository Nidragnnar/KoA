#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace ke {

class Renderer2D;
class Texture;

std::u32string decodificarUtf8(std::string_view s);

// Fonte de pixel com largura própria por letra (Assets/UI/fonte.png + fonte.json, gerados por ferramentas/fonte.ps1).
// Na escala 1, cada pixel da letra é um pixel da tela interna (meia unidade); as maiúsculas têm 5 unidades de altura por escala
class BitmapFont {
public:
    bool carregar(const Texture* t, const std::filesystem::path& json);
    // Sombra por baixo, para ler em cima de qualquer fundo
    void desenhar(Renderer2D& r, std::string_view utf8, glm::vec2 pos, glm::vec4 cor, bool sombra = true, int escala = 1) const;
    void desenharCentralizado(Renderer2D& r, std::string_view utf8, glm::vec2 centro, glm::vec4 cor, bool sombra = true,
                              int escala = 1) const;
    int largura(std::string_view utf8, int escala = 1) const;

private:
    int indice(char32_t c) const;
    const Texture* textura_ = nullptr;
    int celL_ = 1, celA_ = 1, colunas_ = 1, base_ = 0;  // célula na imagem e a linha de base dentro dela
    std::unordered_map<char32_t, int> indices_;
    std::vector<int> larguras_;
};

}