#pragma once
#include <filesystem>
#include <map>
#include <memory>
#include <string>

#include <glm/vec4.hpp>

#include "Engine/Core/Application.h"
#include "Game/Data/GameData.h"
#include "Game/Kingdom/Kingdom.h"
#include "Game/Save/SaveSystem.h"

namespace koa {

class Roteiro;

constexpr const char* VERSAO_JOGO = "1.31.1";
constexpr const char* SLOTS[] = {"Save_001", "Save_002", "Save_003"};

// Preferências do jogador (config.json na pasta do usuário)
struct Opcoes {
    int musica = 6, efeitos = 8;  // 0..10
    bool telaCheia = false;
    // Fase 20: acessibilidade
    std::map<std::string, std::string> teclas;  // ação → nome da tecla (só as trocadas; o resto fica no padrão)
    bool textoGrande = false;                   // conversas, avisos e dicas com letra em dobro
    int velocidadeTexto = 1;                    // 0 lenta, 1 normal, 2 rápida, 3 instantânea
    float letrasPorSegundo() const;
};

// O que as cenas compartilham
struct Contexto {
    ke::Application& app;
    GameData dados;
    std::filesystem::path pastaData;
    std::filesystem::path pastaUsuario;
    std::unique_ptr<SaveSystem> saves;
    std::string slot = "Save_001";  // espaço de save em uso
    Opcoes opcoes;
    Roteiro* roteiro = nullptr;  // teste automatizado (--roteiro)
    int codigoSaida = 0;

    void carregarOpcoes();
    void salvarOpcoes() const;
    void aplicarOpcoes();  // volume, tela cheia e as teclas
};

// Cores da interface
namespace cor {
inline const glm::vec4 texto{0.93f, 0.89f, 0.78f, 1.0f};
inline const glm::vec4 apagado{0.70f, 0.63f, 0.54f, 1.0f};
inline const glm::vec4 ouro{0.93f, 0.76f, 0.40f, 1.0f};
inline const glm::vec4 bom{0.55f, 0.85f, 0.45f, 1.0f};
inline const glm::vec4 ruim{0.92f, 0.38f, 0.32f, 1.0f};
inline const glm::vec4 painel{0.172f, 0.122f, 0.094f, 1.0f};   // madeira queimada
inline const glm::vec4 carvao{0.090f, 0.067f, 0.055f, 1.0f};   // contornos e fundos rebaixados
inline const glm::vec4 borda{0.576f, 0.408f, 0.227f, 1.0f};
}

// Moldura de painel: tábua de madeira queimada com friso de bronze e pregos de ouro (1.30)
void desenharPainel(ke::Renderer2D& r, glm::vec2 pos, glm::vec2 tam);
// 1.30: uma tecla desenhada; devolve a largura
float desenharTecla(ke::Renderer2D& r, const ke::BitmapFont& f, glm::vec2 pos, const std::string& nome);
// Rodapé de painel: "W/S escolher   Esc fechar" vira teclas desenhadas com o nome da ação ao lado (três espaços separam).
// Devolve a área de "fechar/voltar" (x, y, largura, altura; largura 0 = não tem)
glm::vec4 desenharRodape(ke::Renderer2D& r, const ke::BitmapFont& f, const std::string& texto, glm::vec2 centro, bool fundo = false);
// Ajuste de cor da tela para a era (contínua de 0 a 3)
ke::ColorGrade gradeDaEra(float eraVisual);
std::string agoraTexto();

}
