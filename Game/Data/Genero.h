#pragma once
#include <string>

// 1.31.1: a forma do texto de acordo com quem é. Nomes curtos têm "nome_f" nos dados; no texto corrido,
// "{o herdeiro|a herdeira}" escolhe a primeira forma (homem) ou a segunda (mulher). "{nome}", sem barra, fica como está
namespace koa {

inline std::string concordar(std::string texto, bool mulher) {
    for (auto a = texto.find('{'); a != std::string::npos; a = texto.find('{', a)) {
        const auto f = texto.find('}', a);
        if (f == std::string::npos) break;
        const auto barra = texto.find('|', a);
        if (barra == std::string::npos) break;
        if (barra > f) {
            a = f;
            continue;
        }
        const std::string forma = mulher ? texto.substr(barra + 1, f - barra - 1) : texto.substr(a + 1, barra - a - 1);
        texto.replace(a, f - a + 1, forma);
        a += forma.size();
    }
    return texto;
}

}
