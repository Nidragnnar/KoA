#pragma once
#include <array>
#include <string>

#include <glm/vec2.hpp>

#include "Game/Combat/Combate.h"
#include "Game/Player/Player.h"

// 1.32: gestos feitos por código sobre os quadros desenhados (respirar, investir, recuar, trabalhar, cair).
// Só mudam o desenho: posição, colisão e regras continuam as mesmas. Funções puras, sem estado
namespace koa {

// Como o sprite é deformado em volta dos pés
struct Pose {
    glm::vec2 desloc{0.0f};   // em unidades do mundo
    glm::vec2 estica{1.0f};   // largura e altura (os pés não saem do lugar)
    float inclina = 0.0f;     // quanto o topo vai para a direita
    float giro = 0.0f;        // em volta dos pés, em radianos (positivo = cai para a direita)
    float alfa = 1.0f;
};

// Os 4 cantos do sprite (cima-esquerda, cima-direita, baixo-direita, baixo-esquerda) com os pés em `pe`
std::array<glm::vec2, 4> cantosDaPose(const Pose& p, glm::vec2 pe, glm::vec2 tam);

// `fase` separa um personagem do outro, para não respirarem todos juntos
Pose poseParado(float tempo, float fase);
// O que o morador faz no lugar da rotina ("trabalhar", "conversar"...); ação sem gesto = respira
Pose poseAcao(const std::string& acao, Direcao dir, float tempo, float fase);
// Quem está à toa olha para os lados de vez em quando
Direcao olharEmVolta(Direcao dir, float tempo, float fase);
Pose poseAnimal(const std::string& tipo, bool andando, float tempoAnim, float tempo, float fase);
Pose poseHeroi(const Jogador& j, float tempo);
Pose poseSoldado(const Soldado& s, float tempo, float fase);
Pose poseInimigo(const Inimigo& i, const InimigoDef& d, float tempo, float fase);
// 1.33: quadro desenhado para o momento ("arma", "golpe", "abalo", "joelhos"; "" = os 2 do passo). perto = o herói está ao alcance
// 1.35: vale para todas as criaturas, não só para os chefes
std::string poseDesenhada(const Inimigo& i, const InimigoDef& d, bool perto);
// Com quadro próprio, o corpo já está na pose: sobra só o tremor, o avanço e a respiração
Pose poseDoQuadro(const Inimigo& i, const InimigoDef& d, const std::string& quadro, float tempo, float fase);
int quadroInimigo(const Inimigo& i, const InimigoDef& d);  // 0 ou 1; parado fica no 0, e quem flutua desliza no 1
// A queda de quem foi derrotado: k de 0 (de pé) a 1 (sumiu)
Pose poseQueda(const std::string& anima, float k, float lado, glm::vec2 tam);

}
