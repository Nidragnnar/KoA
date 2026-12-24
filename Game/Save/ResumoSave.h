#pragma once
#include <algorithm>
#include <format>
#include <string>

#include "Game/Save/SaveSystem.h"

namespace koa {

// Um espaço de save em uma linha: usado pelo título e pela nova dinastia
struct ResumoSlot {
    bool existe = false;
    std::string texto;  // "Dia 12  Reino Renascido  2h14"
    std::string data;
    int era = -1;       // -1 = vazio ou ilegível
};

inline ResumoSlot resumirSlot(SaveSystem& saves, const std::string& slot) {
    if (!saves.existe(slot)) return {};
    const auto d = saves.carregar(slot);
    if (!d) return {true, "Save ilegível", ""};
    const int minutos = static_cast<int>(d->tempoJogado / 60.0);
    const char* eras[] = {"Reino das Cinzas", "O Despertar da Coroa", "Reino Renascido", "Reino da Alta Fantasia"};
    const int era = std::clamp(static_cast<int>(d->eraVisual + 0.5f), 0, 3);
    std::string t = std::format("Dia {}  {}  {}h{:02}", d->dia, eras[era], minutos / 60, minutos % 60);
    if (d->dinastia.numero > 1) t += std::format("  {}ª dinastia", d->dinastia.numero);  // 1.38
    return {true, t, d->dataHora, era};
}

}
