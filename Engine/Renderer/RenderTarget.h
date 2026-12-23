#pragma once
#include <filesystem>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Engine/Renderer/Shader.h"

namespace ke {

// Ajuste de cor da imagem final: é aqui que a era do reino muda o "clima" da tela
struct ColorGrade {
    float saturacao = 1.0f;
    float contraste = 1.0f;
    float brilho = 0.0f;
    glm::vec3 tinta{1.0f};
    float vinheta = 0.0f;
};

struct Retangulo {
    int x = 0, y = 0, largura = 0, altura = 0;
};

// Maior escala inteira que cabe na janela; se a janela for menor que a base, encolhe proporcionalmente
Retangulo calcularLetterbox(int janelaL, int janelaA, int baseL, int baseA);

// Tela interna (640×360 unidades) ampliada sem borrar. Com densidade 2 ela tem 1280×720 pixels: as projeções continuam em unidades,
// a arte comum (1 pixel por unidade) sai em blocos de 2×2 e a arte em 2x aparece com todo o detalhe
class RenderTarget {
public:
    ~RenderTarget();
    bool criar(int baseL, int baseA, int densidade, const std::filesystem::path& pastaShaders);
    void comecar();  // passa a desenhar na tela interna
    // Aplica o ajuste de cor ao que já foi desenhado (o mundo); o que vier depois (a interface) sai com as cores próprias.
    // Sem esta chamada no quadro, o ajuste vale para a tela toda em apresentar()
    void aplicarCor(const ColorGrade& grade, float tempo);
    void apresentar(glm::ivec2 janela, const ColorGrade& grade, float tempo);

    int largura() const { return largura_; }  // em pixels (base × densidade)
    int altura() const { return altura_; }
    int densidade() const { return densidade_; }
    const Retangulo& ultimaArea() const { return area_; }

private:
    void desenharTela(unsigned textura, const ColorGrade& grade, float tempo);

    unsigned fbo_[2] = {}, cor_[2] = {}, vao_ = 0;  // duas telas: a cor é aplicada de uma para a outra
    int atual_ = 0;
    bool corAplicada_ = false;
    int largura_ = 0, altura_ = 0, baseL_ = 0, baseA_ = 0, densidade_ = 1;
    Shader posProcesso_;
    Retangulo area_;
};

}
