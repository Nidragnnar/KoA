#include "Game/Scenes/TitleScene.h"

#include <cmath>
#include <format>

#include <glm/gtc/matrix_transform.hpp>

#include "Engine/Core/Logger.h"
#include "Game/Demo/Roteiro.h"
#include "Game/Scenes/WorldScene.h"

namespace koa {

TitleScene::TitleScene(Contexto& ctx) : ctx_(ctx), rend_(ctx.app.recursos()) {
    fundo_.carregar(ctx_.dados, ctx_.pastaData);
    fundo_.jogador.pos = {-100, -100};  // o herói ainda não chegou
    fundo_.relogio.minutos = 22 * 60;   // o vilarejo à noite, só tochas e a fogueira
    fundo_.relogio.parado = true;
    fundo_.posicionarMoradores();
    luz_.criar(640, 360);
    cam_.vista = {640, 360};
    cam_.limite = fundo_.tamanhoPixels();
    lerResumos();
}

void TitleScene::lerResumos() {
    maisRecente_.clear();
    eraTitulo_ = 0;
    double maisNovo = -1.0;
    for (int i = 0; i < 3; ++i) {
        resumos_[i] = {};
        if (!ctx_.saves->existe(SLOTS[i])) continue;
        std::string erro;
        const auto d = ctx_.saves->carregar(SLOTS[i], &erro);
        if (!d) {
            resumos_[i] = {true, "Save ilegível", ""};
            continue;
        }
        const int minutos = static_cast<int>(d->tempoJogado / 60.0);
        const char* eras[] = {"Reino das Cinzas", "O Despertar da Coroa", "Reino Renascido", "Reino da Alta Fantasia"};
        resumos_[i] = {true, std::format("Dia {}  {}  {}h{:02}", d->dia, eras[std::clamp(static_cast<int>(d->eraVisual + 0.5f), 0, 3)],
                                         minutos / 60, minutos % 60),
                       d->dataHora};
        // O mais recente pelo arquivo (data_hora é texto para gente ler)
        std::error_code ec;
        const auto quando = std::filesystem::last_write_time(ctx_.saves->pasta() / SLOTS[i] / "metadata.json", ec);
        const double t = ec ? 0.0 : static_cast<double>(quando.time_since_epoch().count());
        if (t > maisNovo) maisNovo = t, maisRecente_ = SLOTS[i], eraTitulo_ = std::clamp(static_cast<int>(d->eraVisual + 0.5f), 0, 3);
    }
}

std::vector<std::string> TitleScene::opcoes() const {
    std::vector<std::string> v;
    if (temSave()) v.push_back("Continuar");
    v.push_back("Novo Jogo");
    if (temSave()) v.push_back("Carregar");
    v.push_back("Opções");
    v.push_back("Controles");
    v.push_back("Sair");
    return v;
}

void TitleScene::novoJogo(const std::string& slot) {
    ctx_.slot = slot;
    ke::log::info("novo jogo no espaço {}", slot);
    ctx_.app.cenas().trocar(std::make_unique<WorldScene>(ctx_, std::nullopt));
}

void TitleScene::carregarSlot(const std::string& slot) {
    std::string erro, aviso;
    auto d = ctx_.saves->carregar(slot, &erro, &aviso);
    if (!d) {
        erro_ = "Save ilegível: " + erro;
        ke::log::erro("carregar {}: {}", slot, erro);
        return;
    }
    if (!aviso.empty()) ke::log::aviso("{}", aviso);
    ctx_.slot = slot;
    ke::log::info("carregando {} ({})", slot, d->dataHora);
    ctx_.app.cenas().trocar(std::make_unique<WorldScene>(ctx_, d));
}

void TitleScene::continuar() {
    if (!maisRecente_.empty()) carregarSlot(maisRecente_);
}

void TitleScene::escolherMenu(const std::string& o) {
    ctx_.app.audio().tocar(ke::Som::Menu);
    if (o == "Continuar") continuar();
    else if (o == "Novo Jogo" || o == "Carregar") {
        slots_ = o == "Novo Jogo" ? Slots::Novo : Slots::Carregar;
        selSlot_ = 0;
        confirmarSubstituir_ = false;
    } else if (o == "Opções") telaOpcoes_.abrirOpcoes();
    else if (o == "Controles") telaOpcoes_.abrirControles();
    else ctx_.app.parar();
}

void TitleScene::entradaSlots() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, cliques_)) {
        slots_ = Slots::Fechado;
        return;
    }
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selSlot_ = (selSlot_ + 2) % 3, confirmarSubstituir_ = false;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selSlot_ = (selSlot_ + 1) % 3, confirmarSubstituir_ = false;
    const int antes = selSlot_;
    const bool clique = listaComMouse(in, cliques_, selSlot_, 3);
    if (selSlot_ != antes) confirmarSubstituir_ = false;  // trocou de espaço: a confirmação era do outro
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    const ResumoSlot& r = resumos_[selSlot_];
    if (slots_ == Slots::Carregar) {
        if (r.existe) carregarSlot(SLOTS[selSlot_]);
        return;
    }
    // Novo jogo: espaço ocupado pede confirmação (o save antigo ainda fica no .bak quando o novo for salvo)
    if (r.existe && !confirmarSubstituir_) {
        confirmarSubstituir_ = true;
        return;
    }
    novoJogo(SLOTS[selSlot_]);
}

void TitleScene::atualizar(double dtD) {
    const float dt = static_cast<float>(dtD);
    tempo_ += dt;
    ctx_.app.audio().definir(0.0f, 1.0f, 0.0f);  // a melodia melancólica das cinzas, à noite
    ctx_.app.audio().definirAmbiente(ke::Ambiente::Nenhum);
    if (ctx_.roteiro) ctx_.roteiro->naTitulo(*this);
    ke::Input& in = ctx_.app.input();
    if (telaOpcoes_.aberta()) telaOpcoes_.entrada(ctx_);
    else if (slots_ != Slots::Fechado) entradaSlots();
    else {
        const auto ops = opcoes();
        const int n = static_cast<int>(ops.size());
        sel_ = std::clamp(sel_, 0, n - 1);
        if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) sel_ = (sel_ + n - 1) % n;
        if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) sel_ = (sel_ + 1) % n;
        const bool clique = listaComMouse(in, cliques_, sel_, n);
        if (in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_SPACE) || clique)
            escolherMenu(ops[sel_]);
        if (in.pressionou(SDL_SCANCODE_ESCAPE)) ctx_.app.parar();
    }

    if (fundoIlustrado()) return;
    // Passeio lento pela vila, do castelo para a praça e de volta
    const glm::vec2 a{500, 130}, b{460, 330};
    cam_.posicionar(glm::mix(a, b, 0.5f + 0.5f * std::sin(tempo_ * 0.05f)));
    fundo_.passo(dt, {});
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    static std::mt19937 rng{3};
    ke::Particula p;
    p.pos = cam_.canto() + glm::vec2(u(rng) * 700.0f - 30.0f, -4.0f);
    p.vel = {8.0f + u(rng) * 10.0f, 12.0f + u(rng) * 10.0f};
    const float g = 0.6f + u(rng) * 0.2f;
    p.cor = {g, g, g, 0.55f};
    p.vida = p.vidaMax = 14.0f;
    part_.emitir(p);
    part_.atualizar(dt);
}

const ke::Texture* TitleScene::fundoIlustrado() const { return ctx_.app.recursos().textura(std::format("Assets/UI/telas/era_{}.png", eraTitulo_)); }

void TitleScene::desenharVila(ke::Renderer2D& r) {
    luz_.comecar(fundo_.relogio.luzAmbiente());
    r.comecar(cam_.projecao());
    rend_.desenharLuzes(r, fundo_, cam_, tempo_);
    r.terminar();
    luz_.terminar();
    r.comecar(cam_.projecao());
    rend_.desenhar(r, fundo_, cam_, tempo_, part_, false);
    r.definirMistura(ke::Mistura::Multiplicar);
    r.quad(luz_.textura(), cam_.canto(), cam_.vista, {0, 1, 1, 0});
    r.definirMistura(ke::Mistura::Normal);
    r.terminar();
    ctx_.app.tela().aplicarCor(grade(), tempo_);
}

void TitleScene::renderizar(float) {
    ke::Renderer2D& r = ctx_.app.renderer();
    const ke::BitmapFont& f = ctx_.app.fonte();
    const ke::Texture* fundo = fundoIlustrado();
    if (!fundo) desenharVila(r);

    r.comecar(glm::ortho(0.0f, 640.0f, 360.0f, 0.0f, -1.0f, 1.0f));
    if (fundo) {
        r.quad(*fundo, {0, 0}, {640, 360}, {0, 0, 1, 1});
        // Sombra atrás do nome (os céus claros pedem mais) e atrás do menu, à esquerda
        const float forca = eraTitulo_ == 0 ? 0.25f : 0.62f;
        for (int i = 0; i < 150; ++i) r.retangulo({0, static_cast<float>(i)}, {640, 1}, {0.03f, 0.03f, 0.05f, (1.0f - i / 150.0f) * forca});
        for (int i = 0; i < 130; ++i) r.retangulo({i * 2.0f, 0}, {2, 360}, {0.02f, 0.02f, 0.03f, (1.0f - i / 130.0f) * forca});
        // Cinza caindo nas eras escuras; na Alta Fantasia, centelhas subindo
        if (eraTitulo_ != 2)
            for (int i = 0; i < 70; ++i) {
                const float vx = 6.0f + i % 5 * 2.5f, vy = 9.0f + i % 7 * 2.0f;
                const float x = std::fmod(i * 97.3f + tempo_ * vx, 660.0f) - 10.0f, y = std::fmod(i * 53.7f + tempo_ * vy, 370.0f) - 5.0f;
                const float tam = i % 6 == 0 ? 1.5f : 1.0f;
                if (eraTitulo_ == 3) r.retangulo({x, 360.0f - y}, {tam, tam}, {0.55f, 0.85f, 1.0f, 0.35f + 0.3f * std::sin(tempo_ * 2.0f + i)});
                else r.retangulo({x, y}, {tam, tam}, {0.72f, 0.7f, 0.68f, eraTitulo_ == 0 ? 0.55f : 0.2f});
            }
    } else r.retangulo({0, 0}, {640, 360}, {0.03f, 0.03f, 0.04f, 0.25f});
    for (int i = 0; i < 60; ++i) r.retangulo({0, 300.0f + i}, {640, 1}, {0.02f, 0.02f, 0.03f, i / 60.0f * (fundo ? 0.55f : 0.8f)});
    const float brilho = 0.85f + 0.15f * std::sin(tempo_ * 1.5f);
    f.desenharCentralizado(r, "KINGDOM OF ASHES", {320, 46}, {cor::ouro.r * brilho, cor::ouro.g * brilho, cor::ouro.b * brilho, 1}, true, 6);
    f.desenharCentralizado(r, "The Last Crown", {320, 78}, cor::texto, true, 3);
    f.desenharCentralizado(r, "— O último herdeiro retorna às terras das cinzas —", {320, 100}, cor::texto);

    // Uma camada por vez: opções/controles, espaços de save ou o menu principal
    const bool menu = slots_ == Slots::Fechado && !telaOpcoes_.aberta();
    cliques_.limpar();
    if (telaOpcoes_.aberta()) telaOpcoes_.desenhar(r, f, ctx_);
    else if (menu) {
        const auto ops = opcoes();
        for (size_t i = 0; i < ops.size(); ++i) {
            const bool s = static_cast<int>(i) == sel_;
            const float y = 186.0f + i * 20.0f;
            const float xm = fundo ? 24.0f : 250.0f;  // com a ilustração, o menu fica à esquerda, fora do castelo
            cliques_.area({xm, y - 9}, {140, 18}, static_cast<int>(i));
            if (s) {
                r.retangulo({xm, y - 8}, {140, 16}, {0.45f, 0.36f, 0.22f, 0.45f});
                r.contorno({xm, y - 8}, {140, 16}, cor::borda);
            }
            f.desenharCentralizado(r, ops[i], {xm + 70, y}, s ? cor::ouro : cor::texto, true, 2);
        }
    } else {
        const glm::vec2 p{150, 170}, s{340, 130};
        desenharPainel(r, p, s);
        cliques_.area(p, s, Cliques::PAINEL);
        f.desenharCentralizado(r, slots_ == Slots::Novo ? "Novo jogo: escolha um espaço" : "Carregar: escolha um espaço", {320, p.y + 13},
                               cor::ouro, true, 2);
        for (int i = 0; i < 3; ++i) {
            const float y = p.y + 32 + i * 28.0f;
            const bool sel = i == selSlot_;
            if (sel) r.retangulo({p.x + 8, y - 4}, {s.x - 16, 25}, {0.45f, 0.36f, 0.22f, 0.45f});
            cliques_.area({p.x + 8, y - 4}, {s.x - 16, 26}, i);
            const ResumoSlot& rs = resumos_[i];
            f.desenhar(r, std::format("Espaço {}", i + 1), {p.x + 16, y}, sel ? cor::ouro : cor::texto);
            f.desenhar(r, rs.existe ? rs.texto : "Vazio", {p.x + 96, y}, rs.existe ? cor::texto : cor::apagado);
            if (rs.existe) f.desenhar(r, rs.data, {p.x + 96, y + 10}, cor::apagado);
        }
        if (confirmarSubstituir_)
            f.desenharCentralizado(r, "Este espaço tem um jogo salvo. E ou clique de novo para substituir.", {320, p.y + s.y + 11}, cor::ruim);
        else desenharRodape(r, f, "W/S escolher   E confirmar   Esc voltar", {320, p.y + s.y + 14}, true);
    }
    if (!erro_.empty()) f.desenharCentralizado(r, erro_, {320, 318}, cor::ruim);
    f.desenhar(r, std::string("v") + VERSAO_JOGO, {6, 348}, cor::apagado);
    if (menu) {
        desenharRodape(r, f, "W/S escolher   Enter confirmar", {560, 349});
    }
    r.terminar();
}

}
