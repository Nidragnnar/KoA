// Gera Assets/Sprites/atlas.png e atlas.json
// Uso: AssetGen <pasta Assets/Sprites> [--procedurais <pasta>]
// Se existir Assets/Arte/<nome>.png com o tamanho do sprite, ele entra no lugar do procedural.
// --procedurais grava cada sprite procedural em <pasta>/<nome>.png (base para gerar a arte final)
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "Eras.h"
#include "Sprites.h"

namespace fs = std::filesystem;

namespace {

bool gravarPng(const fs::path& arquivo, const gen::Img& img) {
    return stbi_write_png(arquivo.string().c_str(), img.w, img.h, 4, img.p.data(), img.w * 4) != 0;
}

// Troca o sprite pela arte importada quando o PNG existe e tem exatamente o mesmo tamanho, ou exatamente o dobro
// (1.28: arte em 2x, densidade 2: ocupa no mundo o mesmo lugar, com o dobro de detalhe)
bool importar(const fs::path& pastaArte, const std::string& nome, gen::Img& img) {
    const fs::path arquivo = pastaArte / (nome + ".png");
    if (!fs::exists(arquivo)) return false;
    int w = 0, h = 0, canais = 0;
    unsigned char* dados = stbi_load(arquivo.string().c_str(), &w, &h, &canais, 4);
    if (!dados) {
        std::fprintf(stderr, "aviso: %s ilegível, mantido o procedural\n", arquivo.string().c_str());
        return false;
    }
    int densidade = 0;
    if (w == img.w && h == img.h) densidade = 1;
    else if (w == img.w * 2 && h == img.h * 2) densidade = 2;
    if (densidade) {
        gen::Img nova(w, h);
        nova.densidade = densidade;
        std::memcpy(nova.p.data(), dados, nova.p.size() * 4);
        img = std::move(nova);
    } else {
        std::fprintf(stderr, "aviso: %s tem %dx%d, o sprite pede %dx%d (ou %dx%d em 2x); mantido o procedural\n", arquivo.string().c_str(), w, h,
                     img.w, img.h, img.w * 2, img.h * 2);
    }
    stbi_image_free(dados);
    return densidade != 0;
}

}

int main(int argc, char** argv) {
    fs::path saida = "Assets/Sprites", pastaProcedurais;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--procedurais") == 0 && i + 1 < argc) pastaProcedurais = argv[++i];
        else saida = argv[i];
    }
    fs::create_directories(saida);

    auto sprites = gen::gerarTodos();
    if (!pastaProcedurais.empty()) {
        fs::create_directories(pastaProcedurais);
        for (const auto& [nome, img] : sprites)
            if (!gravarPng(pastaProcedurais / (nome + ".png"), img)) std::fprintf(stderr, "falha ao gravar %s\n", nome.c_str());
    }
    // Arte final (NidraIA) em Assets/Arte, ao lado de Assets/Sprites
    const fs::path pastaArte = fs::absolute(saida).parent_path() / "Arte";
    int importados = 0;
    for (auto& [nome, img] : sprites) importados += importar(pastaArte, nome, img) ? 1 : 0;
    // Versões de cada era, derivadas da arte já importada (o estilo do NidraIA acompanha a evolução)
    auto eras = gen::gerarEras(sprites);
    const size_t qtdEras = eras.size();
    for (auto& e : eras) sprites.push_back(std::move(e));
    for (auto& e : gen::gerarTerrasDosPovos(sprites)) sprites.push_back(std::move(e));  // 1.40: antes das bordas, que recortam a neve também
    // 1.21: recortes das bordas entre chãos, de cada era e estilo (depois das eras, para recortar a versão certa)
    auto bordas = gen::gerarBordas(sprites);
    const size_t qtdBordas = bordas.size();
    for (auto& b : bordas) sprites.push_back(std::move(b));

    // Empacotamento em prateleiras, dos mais altos aos mais baixos (1 px de folga entre eles)
    std::vector<size_t> ordem(sprites.size());
    for (size_t i = 0; i < ordem.size(); ++i) ordem[i] = i;
    std::ranges::stable_sort(ordem, [&](size_t a, size_t b) { return sprites[a].second.h > sprites[b].second.h; });

    const int L = 2048;  // 1.28: a arte em 2x ocupa quatro vezes a área
    int x = 0, y = 0, alturaPrateleira = 0;
    nlohmann::json j = nlohmann::json::object();
    std::vector<std::tuple<size_t, int, int>> posicoes;
    for (size_t i : ordem) {
        const auto& img = sprites[i].second;
        if (x + img.w > L) {
            x = 0;
            y += alturaPrateleira + 1;
            alturaPrateleira = 0;
        }
        posicoes.emplace_back(i, x, y);
        j[sprites[i].first] = {{"x", x}, {"y", y}, {"w", img.w}, {"h", img.h}};
        if (img.densidade != 1) j[sprites[i].first]["d"] = img.densidade;  // o jogo desenha com w/d × h/d unidades
        x += img.w + 1;
        alturaPrateleira = std::max(alturaPrateleira, img.h);
    }
    const int A = (y + alturaPrateleira + 63) / 64 * 64;  // 1.40: de 64 em 64 (dobrar a altura por poucas linhas gastaria memória de vídeo à toa)

    gen::Img atlas(L, A);
    for (const auto& [i, px, py] : posicoes) atlas.colar(sprites[i].second, px, py);
    const auto png = (saida / "atlas.png").string();
    if (!stbi_write_png(png.c_str(), L, A, 4, atlas.p.data(), L * 4)) {
        std::fprintf(stderr, "falha ao gravar %s\n", png.c_str());
        return 1;
    }
    std::ofstream(saida / "atlas.json") << j.dump(1);

    // Ícone: PNG para a janela e .ico (com PNG dentro) para o executável
    // 1.31: com arte importada em Assets/Arte/app/icone_<lado>.png, ela vale no lugar da procedural
    auto lerIcone = [&](int lado) {
        gen::Img i = gen::iconeCoroa(lado);
        importar(pastaArte / "app", std::format("icone_{}", lado), i);
        return i;
    };
    const gen::Img icone = lerIcone(64);
    gravarPng(fs::absolute(saida).parent_path() / "UI" / "icone.png", icone);
    std::vector<unsigned char> png256;
    const gen::Img grande = lerIcone(256);
    stbi_write_png_to_func([](void* ctx, void* dados, int n) {
        auto* v = static_cast<std::vector<unsigned char>*>(ctx);
        v->insert(v->end(), static_cast<unsigned char*>(dados), static_cast<unsigned char*>(dados) + n);
    }, &png256, 256, 256, 4, grande.p.data(), 256 * 4);
    const fs::path ico = fs::absolute(saida).parent_path().parent_path() / "Game" / "icone.ico";
    if (fs::exists(ico.parent_path())) {
        std::ofstream f(ico, std::ios::binary);
        auto u16 = [&](uint16_t v) { f.put(static_cast<char>(v & 255)).put(static_cast<char>(v >> 8)); };
        auto u32 = [&](uint32_t v) { u16(static_cast<uint16_t>(v & 0xFFFF)); u16(static_cast<uint16_t>(v >> 16)); };
        u16(0), u16(1), u16(1);              // cabeçalho: ícone com 1 imagem
        f.put(0).put(0).put(0).put(0);       // 256×256 (0 = 256), sem paleta
        u16(1), u16(32);                     // planos, bits por pixel
        u32(static_cast<uint32_t>(png256.size())), u32(22);
        f.write(reinterpret_cast<const char*>(png256.data()), static_cast<std::streamsize>(png256.size()));
    }
    std::printf("%zu sprites (%d da arte importada, %zu de eras, %zu de bordas) -> %s (%dx%d)\n", sprites.size(), importados, qtdEras, qtdBordas,
                png.c_str(), L, A);
    return 0;
}
