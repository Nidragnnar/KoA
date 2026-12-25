#include "Game/Scenes/WorldScene.h"

#include <chrono>

#include <format>

#include <SDL3/SDL_keyboard.h>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "Engine/Core/Logger.h"
#include "Game/Demo/Roteiro.h"
#include "Game/Exploration/Components.h"
#include "Game/Save/ResumoSave.h"
#include "Game/Scenes/TitleScene.h"

namespace koa {

namespace {
const std::vector<std::string> OPCOES_PAUSA = {"Continuar", "Salvar", "Opções", "Controles", "Voltar ao título", "Sair do jogo"};

// Fase 20: as abas do Livro do Reino, na ordem da faixa (cada uma é um painel que já existia, com a sua tecla)
struct AbaLivro {
    const char* nome;
    Painel painel;
    const char* acao;
};
constexpr AbaLivro ABAS_LIVRO[] = {{"Reino", Painel::Reino, "reino"},       {"Mercado", Painel::Mercado, "mercado"},
                                   {"Terras", Painel::Regioes, "terras"},    {"Conselho", Painel::Conselho, "conselho"},
                                   {"Povo", Painel::Povo, "povo"},           {"Vizinhos", Painel::Vizinhos, "vizinhos"},
                                   {"Família", Painel::Familia, "familia"},
                                   {"Diário", Painel::Diario, "diario"},     {"Crônicas", Painel::Cronicas, "cronicas"},
                                   {"Avisos", Painel::Mensagens, "mensagens"}};
constexpr int N_ABAS = static_cast<int>(std::size(ABAS_LIVRO));

std::string nomeTecla(const ke::Input& in, const char* acao) {
    const char* n = SDL_GetScancodeName(in.tecla(acao));
    return n && *n ? n : "?";
}
}

WorldScene::WorldScene(Contexto& ctx, std::optional<DadosSave> save, std::optional<Heranca> heranca)
    : ctx_(ctx), rend_(ctx.app.recursos()), hud_(ctx.app.recursos(), ctx.app.fonte(), ctx.dados) {
    std::string erro;
    carregou_ = mundo_.carregar(ctx_.dados, ctx_.pastaData, &erro);
    if (!carregou_) ke::log::erro("mundo não carregou: {}", erro);
    if (save) {
        mundo_.aplicar(*save);
        hud_.aviso(mundo_.concorda("{Bem-vindo de volta, herdeiro|Bem-vinda de volta, herdeira}."), cor::texto);
    } else {
        hud_.aviso(heranca ? heranca->numero > 2 ? "Valdren já conhece este brasão." : "Alguém em Valdren reconhece o brasão." : "As terras de Valdren aguardam seu herdeiro.", cor::texto);
        if (!ctx_.roteiro) mundo_.semear(std::random_device{}());  // fase 17: cada jogo novo com a própria sorte (o roteiro repete igual)
        if (carregou_ && heranca) {  // 1.38: a nova dinastia já nasce salva, para a herança não se perder
            mundo_.fundarDinastia(*heranca);
            salvar();
            leitura_ = "dinastia";
            abrir(Painel::Leitura);
        }
    }
    luz_.criar(640, 360);
    cam_.vista = {640, 360};
    cam_.limite = mundo_.tamanhoPixels();
    cam_.posicionar(mundo_.jogador.pos - glm::vec2(0, 10));
}

ke::ColorGrade WorldScene::grade() const {
    ke::ColorGrade g = gradeDaEra(mundo_.reino.eraVisual);
    if (const FinalCoroa* c = mundo_.coroaAtual(); c && mundo_.noVilarejo()) g = {c->saturacao, c->contraste, c->brilho, c->tinta, c->vinheta};  // 1.18
    // Cada estação puxa a cor um pouco para o seu lado
    static const glm::vec3 tintas[4] = {{1.00f, 1.00f, 1.00f}, {1.03f, 1.01f, 0.95f}, {1.06f, 0.97f, 0.88f}, {0.92f, 0.97f, 1.06f}};
    g.tinta *= tintas[static_cast<int>(mundo_.relogio.estacao())];
    g.tinta *= mundo_.tempoAqui().luz;  // fase 18: chuva e tempestade escurecem, neve clareia
    return g;
}

// Fase 17: a captura do estado é rápida e fica no quadro; a gravação dos arquivos vai para outra thread
// (só uma por vez). O aviso "Jogo salvo" aparece quando ela termina
bool WorldScene::salvar() {
    esperarGravacao();
    const auto inicio = std::chrono::steady_clock::now();
    DadosSave d = mundo_.capturar();
    d.versaoJogo = VERSAO_JOGO;
    d.dataHora = agoraTexto();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - inicio).count();
    gravando_ = std::async(std::launch::async, [saves = ctx_.saves.get(), slot = ctx_.slot, dados = std::move(d)] {
        const auto t0 = std::chrono::steady_clock::now();
        std::string erro;
        const bool ok = saves->salvar(dados, slot, &erro);
        return Gravacao{ok ? "" : (erro.empty() ? "erro desconhecido" : erro),
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()};
    });
    msCaptura_ = ms;
    return true;
}

void WorldScene::verificarGravacao(bool esperar) {
    if (!gravando_.valid()) return;
    if (!esperar && gravando_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    const Gravacao g = gravando_.get();
    gravouBem_ = g.erro.empty();
    if (!g.erro.empty()) {
        hud_.aviso("Não consegui salvar: " + g.erro, cor::ruim);
        ke::log::erro("salvar: {}", g.erro);
        return;
    }
    hud_.aviso("Jogo salvo.", cor::bom);
    ke::log::info("jogo salvo em {} (captura {:.1f} ms no quadro, gravação {:.1f} ms em segundo plano)", ctx_.saves->pasta().string(),
                  msCaptura_, g.ms);
}

WorldScene::~WorldScene() { esperarGravacao(); }

std::vector<std::string> WorldScene::opcoesPainel() const {
    std::vector<std::string> o;
    const BuildingData* b = mundo_.reino.construcao(painel_);
    const BuildingDef* d = b ? mundo_.def(*b) : nullptr;
    if (d && d->nivel(b->level + 1)) o.push_back("Reconstruir");
    // Fase 17: as ações do painel vêm dos dados ("acoes" em construcoes.json), na ordem de lá
    if (b && d && b->constructed)
        for (const std::string& a : d->acoes) {
            if (a == "dormir") o.push_back("Dormir até amanhã");
            else if (a == "cozinhar") o.push_back("Cozinhar");
            else if (a == "forjar") o.push_back("Forjar equipamento");
            else if (a == "guilda") o.push_back("Abrir a guilda");
            else if (a == "guarda" && mundo_.guardaDisponivel()) o.push_back(std::format("Guarda Real ({} esquadras)", mundo_.esquadras.size()));
            else if (a == "alas") o.push_back(std::format("Alas do castelo ({} de {})", mundo_.alas.size(), mundo_.vagasAlas()));
            else if (a == "brasao") o.push_back("Brasão da linhagem");
            else if (a == "reparar") {
                const Custo c = mundo_.custoReparo();
                if (!c.empty()) o.push_back(std::format("Reparar portão ({} pedra, {} madeira)", c.at("pedra"), c.at("madeira")));
            } else if (a == "mercado") o.push_back("Negociar no mercado");
        }
    o.push_back("Fechar");
    return o;
}

std::vector<std::string> WorldScene::opcoesForja() const {
    std::vector<std::string> v;
    for (const auto& id : ctx_.dados.ordemEquipamentos)
        if (ctx_.dados.equipamentos.at(id).forja > 0) v.push_back(id);
    return v;
}

void WorldScene::entradaForja() {
    ke::Input& in = ctx_.app.input();
    const auto opcoes = opcoesForja();
    const int n = static_cast<int>(opcoes.size());
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_Q) || cliqueFecha(in, hud_.cliques)) fechar(Painel::Forja);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selForja_ = (selForja_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selForja_ = (selForja_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selForja_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)
        mundo_.forjar(opcoes[selForja_]);
}

void WorldScene::entradaCronicas() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("cronicas") || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Cronicas);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT) || in.pressionou(SDL_SCANCODE_D) ||
        in.pressionou(SDL_SCANCODE_RIGHT))
        abaCronicas_ = 1 - abaCronicas_;
    // Abas também no clique (ids 100 e 101)
    if (const int id = hud_.cliques.em(in.mouse()); in.clicou(ke::BotaoMouse::Esquerdo) && (id == 100 || id == 101)) {
        abaCronicas_ = id - 100;
        return;
    }
    const bool cima = in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP) || in.roda() > 0.0f;
    const bool baixo = in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN) || in.roda() < 0.0f;
    if (abaCronicas_ == 0) {
        const int n = static_cast<int>(mundo_.cronicas.size());
        if (cima) rolagem_ = std::max(0, rolagem_ - 1);
        if (baixo) rolagem_ = std::min(std::max(0, n - 1), rolagem_ + 1);
    } else {
        const int n = static_cast<int>(ctx_.dados.lore.pistas.size());
        if (cima) selFragmento_ = (selFragmento_ + n - 1) % n;
        if (baixo) selFragmento_ = (selFragmento_ + 1) % n;
        const bool clique = listaComMouse(in, hud_.cliques, selFragmento_, n);
        const PistaDef& p = ctx_.dados.lore.pistas[selFragmento_];
        if ((in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) &&
            mundo_.marcos.contains("pista:" + p.id))
            leitura_ = p.id, abrir(Painel::Leitura);
    }
}

void WorldScene::entradaLoja() {
    ke::Input& in = ctx_.app.input();
    const NpcDef& npc = ctx_.dados.npcs.at(loja_);
    const auto& itens = npc.loja;
    // Fase 20: na banca do mercador viajante, duas linhas a mais: vender a ele e encomendar
    const int n = static_cast<int>(itens.size()) + (npc.visitante() ? 2 : 0);
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_Q) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Loja);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selLoja_ = (selLoja_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selLoja_ = (selLoja_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selLoja_, n);
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    if (selLoja_ < static_cast<int>(itens.size())) {
        mundo_.comprar(loja_, itens[selLoja_].id);
        return;
    }
    const int aba = selLoja_ - static_cast<int>(itens.size());
    fechar(Painel::Loja);
    abrirMercado(true, aba);
}

void WorldScene::entradaJogo() {
    ke::Input& in = ctx_.app.input();
    EntradaMundo e;
    // Fase 20: as teclas vêm das ações (trocáveis nas opções); setas e Espaço continuam valendo
    if (in.segurandoAcao("esquerda") || in.segurando(SDL_SCANCODE_LEFT)) e.mover.x -= 1;
    if (in.segurandoAcao("direita") || in.segurando(SDL_SCANCODE_RIGHT)) e.mover.x += 1;
    if (in.segurandoAcao("cima") || in.segurando(SDL_SCANCODE_UP)) e.mover.y -= 1;
    if (in.segurandoAcao("baixo") || in.segurando(SDL_SCANCODE_DOWN)) e.mover.y += 1;
    e.interagir = in.pressionouAcao("interagir") || in.pressionou(SDL_SCANCODE_SPACE);
    e.interagirSegurando = in.segurandoAcao("interagir") || in.segurando(SDL_SCANCODE_SPACE);
    e.atacar = in.pressionouAcao("atacar");
    // Fase 20: o botão do Livro; 1.30: Obras e Avisos também são botões
    const int botao = in.clicou(ke::BotaoMouse::Esquerdo) ? hud_.cliques.em(in.mouse()) : -1;
    if (botao == Hud::ID_LIVRO || botao == Hud::ID_AVISOS) {
        abrirAba(botao == Hud::ID_LIVRO ? abaLivro_ : N_ABAS - 1);
        return;
    }
    // Clique esquerdo: ataca virado para o cursor (o J ataca para onde o herói já olha)
    auto mirar = [&] {
        if (mundo_.jogador.acao > 0.0f) return;
        const glm::vec2 d = cam_.canto() + in.mouse() - (mundo_.jogador.pos - glm::vec2(0, 10));
        if (std::abs(d.x) > std::abs(d.y)) mundo_.jogador.dir = d.x < 0 ? Direcao::Esquerda : Direcao::Direita;
        else if (std::abs(d.y) > 0.0f) mundo_.jogador.dir = d.y < 0 ? Direcao::Cima : Direcao::Baixo;
    };
    if (in.clicou(ke::BotaoMouse::Esquerdo) && mundo_.pescando()) {
        e.interagir = true;  // pescando, o clique puxa a linha
    } else if (in.clicou(ke::BotaoMouse::Esquerdo)) {
        e.atacar = true;
        mirar();
    } else if (in.segurandoMouse(ke::BotaoMouse::Esquerdo) && !mundo_.pescando() && glm::length(e.mover) < 0.1f) {
        mirar();  // 1.19: segurando o botão, o golpe forte sai para o lado do cursor
    }
    e.comer = in.pressionouAcao("comer");
    // 1.16: esquiva (Shift ou botão direito) e o ataque segurado (1.19: o golpe forte sai quando a carga enche)
    e.esquivar = in.pressionouAcao("esquivar") || in.clicou(ke::BotaoMouse::Direito);
    e.atacarSegurando = in.segurandoAcao("atacar") || (in.segurandoMouse(ke::BotaoMouse::Esquerdo) && !mundo_.pescando());
    if (in.pressionou(SDL_SCANCODE_ESCAPE)) {
        abrir(Painel::Pausa);
        selPausa_ = 0;
        return;
    }
    if (in.pressionouAcao("salvar")) salvar();
    // Fase 20: cada aba do Livro abre pela sua tecla; o Livro (Tab) abre na última aba usada
    if (in.pressionouAcao("livro")) {
        abrirAba(abaLivro_);
        return;
    }
    for (int k = 0; k < N_ABAS; ++k)
        if (in.pressionouAcao(ABAS_LIVRO[k].acao)) {
            abrirAba(k);
            return;
        }
    if (in.pressionouAcao("guarda")) {  // 1.15
        abrir(Painel::Guarda);
        selGuarda_ = confirmarDispensa_ = 0;
        return;
    }
    if (in.pressionouAcao("obras") || botao == Hud::ID_OBRAS) {
        if (!mundo_.noVilarejo()) hud_.aviso("Só dá para construir no vilarejo.", cor::ruim);
        else abrir(Painel::MenuObras);
        return;
    }
    mundo_.passo(static_cast<float>(1.0 / 60.0), e);
}

std::string WorldScene::propostoConselho() const {
    const auto& cargos = ctx_.dados.conselho.cargos;
    if (selConselho_ < 0 || selConselho_ >= static_cast<int>(cargos.size())) return "";
    if (proposta_ < 0) return mundo_.ocupante(cargos[selConselho_].id);
    const auto cand = mundo_.candidatos();
    return proposta_ == 0 || proposta_ > static_cast<int>(cand.size()) ? "" : cand[proposta_ - 1];
}

void WorldScene::entradaConselho() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionouAcao("conselho") || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Conselho);
        return;
    }
    if (!mundo_.conselhoFormado()) return;
    const auto& cargos = ctx_.dados.conselho.cargos;
    const int nCargos = static_cast<int>(cargos.size());
    const int n = nCargos + (mundo_.decisaoAtual() ? 1 : 0);  // a última linha é o caso esperando
    selConselho_ = std::clamp(selConselho_, 0, n - 1);
    const int antes = selConselho_;
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selConselho_ = (selConselho_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selConselho_ = (selConselho_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selConselho_, n);
    // Setas clicáveis do seletor (300 + linha = anterior, 310 + linha = próximo)
    const int seta = in.clicou(ke::BotaoMouse::Esquerdo) ? hud_.cliques.em(in.mouse()) : -1;
    if (seta >= 300 && seta < 320) selConselho_ = seta % 10;
    if (selConselho_ != antes) proposta_ = -1;  // outro cargo: começa por quem já está nele
    int dir = 0;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT) || (seta >= 300 && seta < 310)) dir = -1;
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT) || (seta >= 310 && seta < 320)) dir = 1;
    if (dir != 0 && selConselho_ < nCargos) {
        // Lista: vago, depois os moradores
        const auto cand = mundo_.candidatos();
        const int total = static_cast<int>(cand.size()) + 1;
        int atual = proposta_;
        if (atual < 0) {
            const std::string quem = mundo_.ocupante(cargos[selConselho_].id);
            const auto it = std::ranges::find(cand, quem);
            atual = quem.empty() || it == cand.end() ? 0 : static_cast<int>(it - cand.begin()) + 1;
        }
        proposta_ = (atual + dir + total) % total;
        ctx_.app.audio().tocar(ke::Som::Menu);
    }
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
        if (selConselho_ == nCargos) {
            abrir(Painel::Decisao);  // abre o caso por cima do conselho
            selDecisao_ = 0;
        } else if (const std::string quem = propostoConselho(); quem != mundo_.ocupante(cargos[selConselho_].id)) {
            mundo_.nomear(cargos[selConselho_].id, quem);
            proposta_ = -1;
        }
    }
}

void WorldScene::entradaGuilda() {
    ke::Input& in = ctx_.app.input();
    const DadosGuilda& dg = ctx_.dados.guilda;
    const auto recrutados = hud_.aventureirosRecrutados(mundo_);
    const bool montando = abaGuilda_ == 0 && passoExpedicao_ == 1 && mundo_.expedicao.destino.empty();
    // Esc volta da montagem do grupo para os destinos; senão fecha
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        if (montando && in.pressionou(SDL_SCANCODE_ESCAPE)) passoExpedicao_ = 0, selGuilda_ = 0;
        else fechar(Painel::Guilda);
        return;
    }
    // Abas: A/D ou clique (100..102)
    int aba = abaGuilda_;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT)) aba = (aba + 2) % 3;
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT)) aba = (aba + 1) % 3;
    const int clicado = in.clicou(ke::BotaoMouse::Esquerdo) ? hud_.cliques.em(in.mouse()) : -1;
    if (clicado >= 100 && clicado <= 102) aba = clicado - 100;
    if (aba != abaGuilda_) {
        abaGuilda_ = aba;
        selGuilda_ = passoExpedicao_ = 0;
        return;
    }
    // Tamanho da lista da aba atual
    int n = 0;
    if (abaGuilda_ == 0 && mundo_.expedicao.destino.empty()) n = passoExpedicao_ == 0 ? static_cast<int>(dg.destinos.size()) : static_cast<int>(recrutados.size()) + 1;
    else if (abaGuilda_ == 1) n = static_cast<int>(recrutados.size());
    else if (abaGuilda_ == 2) n = static_cast<int>(mundo_.reliquias.size());
    if (n == 0) return;
    selGuilda_ = std::clamp(selGuilda_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selGuilda_ = (selGuilda_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selGuilda_ = (selGuilda_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selGuilda_, n);
    const bool confirmar = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique;
    if (abaGuilda_ == 0 && passoExpedicao_ == 0 && confirmar) {
        const DestinoDef& d = dg.destinos[selGuilda_];
        if (mundo_.destinoAberto(d)) {
            destinoSel_ = d.id;
            grupoSel_.clear();
            passoExpedicao_ = 1;
            selGuilda_ = 0;
        } else {
            hud_.aviso("Ninguém conhece o caminho para lá.", cor::ruim);
        }
    } else if (montando && confirmar) {
        if (selGuilda_ < static_cast<int>(recrutados.size())) {
            // Põe ou tira do grupo (só quem está pronto, até o máximo)
            const std::string& id = recrutados[selGuilda_];
            if (const auto it = std::ranges::find(grupoSel_, id); it != grupoSel_.end()) grupoSel_.erase(it);
            else if (!mundo_.aventureiroPronto(id)) hud_.aviso(dg.aventureiro(id)->nome + (dg.aventureiro(id)->feminino ? " não está pronta." : " não está pronto."), cor::ruim);
            else if (static_cast<int>(grupoSel_.size()) >= dg.grupoMax) hud_.aviso(std::format("O grupo vai com até {} aventureiros.", dg.grupoMax), cor::ruim);
            else grupoSel_.push_back(id);
        } else if (mundo_.partir(destinoSel_, grupoSel_)) {
            passoExpedicao_ = 0;
            selGuilda_ = 0;
            grupoSel_.clear();
        }
    } else if (abaGuilda_ == 2) {
        // Clique na linha só escolhe (para ler); expor é no E ou no botão
        const std::string id = mundo_.reliquias[selGuilda_].id;
        const bool tecla = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE);
        if (tecla || clicado == 500) mundo_.exporReliquia(id, !mundo_.reliquias[selGuilda_].exposta);
        if (in.pressionou(SDL_SCANCODE_P) || clicado == 501) mundo_.purificarReliquia(id);
    }
}

void WorldScene::entradaDecisao() {
    ke::Input& in = ctx_.app.input();
    const DecisaoDef* d = mundo_.decisaoAtual();
    if (!d || in.pressionou(SDL_SCANCODE_ESCAPE)) {  // Esc deixa para depois: o caso espera no conselho (G)
        fechar(Painel::Decisao);
        return;
    }
    const int n = static_cast<int>(d->opcoes.size());
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selDecisao_ = (selDecisao_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selDecisao_ = (selDecisao_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selDecisao_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
        const std::string opcao = d->opcoes[selDecisao_].id;
        if (mundo_.decidir(opcao)) fechar(Painel::Decisao);
    }
}

// 1.39: o emissário na praça. E responde; Esc deixa para depois (ele espera até o fim da tarde)
void WorldScene::entradaAudiencia() {
    ke::Input& in = ctx_.app.input();
    const bool ok = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE);
    // 1.40: com quem lidera, a conversa continua depois de cada resposta, até a despedida
    if (audiencia_.lider && !respostaAudiencia_.empty() && !despediuSe_ && (ok || in.clicou(ke::BotaoMouse::Esquerdo))) {
        audiencia_ = mundo_.audienciaDoLider(true);
        respostaAudiencia_.clear();
        const auto livre = std::ranges::find_if(audiencia_.opcoes, [](const OpcaoAudiencia& o) { return o.falta.empty(); });
        selAudiencia_ = static_cast<int>(livre == audiencia_.opcoes.end() ? 0 : livre - audiencia_.opcoes.begin());  // a primeira que ainda dá
        return;
    }
    if (!respostaAudiencia_.empty() || audiencia_.respondida || audiencia_.opcoes.empty()) {
        if (ok || in.pressionou(SDL_SCANCODE_ESCAPE) || in.clicou(ke::BotaoMouse::Esquerdo)) fechar(Painel::Audiencia);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_ESCAPE)) {
        fechar(Painel::Audiencia);
        return;
    }
    const int n = static_cast<int>(audiencia_.opcoes.size());
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selAudiencia_ = (selAudiencia_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selAudiencia_ = (selAudiencia_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selAudiencia_, n);
    if (!ok && !clique) return;
    const std::string id = audiencia_.opcoes[selAudiencia_].id;
    respostaAudiencia_ = audiencia_.lider ? mundo_.responderAoLider(id) : mundo_.responderAudiencia(id);
    despediuSe_ = id == "adeus";
}

void WorldScene::entradaEscolha() {
    ke::Input& in = ctx_.app.input();
    const EscolhaDef& d = ctx_.dados.escolhas.at(escolha_);
    const int n = static_cast<int>(d.opcoes.size());
    // Esc adia a decisão: o chefe continua de joelhos (E perto dele abre de novo)
    if (in.pressionou(SDL_SCANCODE_ESCAPE)) {
        fechar(Painel::Escolha);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selEscolha_ = (selEscolha_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selEscolha_ = (selEscolha_ + 1) % n;
    // Clique fora do painel não fecha: uma decisão dessas não se perde por um clique sem querer
    const bool clique = listaComMouse(in, hud_.cliques, selEscolha_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
        const std::string id = escolha_;
        if (mundo_.escolher(id, d.opcoes[selEscolha_].id)) fechar(Painel::Escolha);
    }
    mundo_.passo(static_cast<float>(1.0 / 60.0), {});
}

// 1.36: o chamado do reinado: escolher um dos dois, ou acompanhar o que foi aceito (e mandar emissários)
void WorldScene::entradaChamado() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Chamado);
        return;
    }
    const auto acoes = hud_.acoesChamado(mundo_);
    const int n = static_cast<int>(acoes.size());
    if (n > 0) {
        selChamado_ = std::clamp(selChamado_, 0, n - 1);
        if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP) || in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT)) selChamado_ = (selChamado_ + n - 1) % n;
        if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN) || in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT)) selChamado_ = (selChamado_ + 1) % n;
        const bool clique = listaComMouse(in, hud_.cliques, selChamado_, n);
        if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
            const std::string a = acoes[selChamado_], id = a.substr(2);
            if (a.starts_with("e:")) {
                mundo_.mandarEmissario(id);
            } else if (mundo_.aceitarChamado(id)) {
                ke::log::info("chamado aceito: {} ({})", id, mundo_.chamado.alvo);
                ctx_.app.audio().tocar(ke::Som::Construir);
                selChamado_ = 0;
                if (id != "unir") fechar(Painel::Chamado);  // a união já começa com um emissário
                salvar();
            }
        }
    }
    mundo_.passo(static_cast<float>(1.0 / 60.0), {});
}

// 1.37: o destino de um irmão; ao fechar, volta para a família
void WorldScene::entradaIrmao() {
    ke::Input& in = ctx_.app.input();
    const auto opcoes = mundo_.destinosDe(irmao_);
    const int n = static_cast<int>(opcoes.size());
    if (n == 0 || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Irmao);
        abrir(Painel::Familia);
        return;
    }
    selIrmao_ = std::clamp(selIrmao_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selIrmao_ = (selIrmao_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selIrmao_ = (selIrmao_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selIrmao_, n);
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    if (!mundo_.destinar(irmao_, opcoes[selIrmao_].id)) return;
    ctx_.app.audio().tocar(ke::Som::Construir);
    fechar(Painel::Irmao);
    abrir(Painel::Familia);
    salvar();
}

void WorldScene::entradaDisputa() {
    ke::Input& in = ctx_.app.input();
    const auto opcoes = mundo_.opcoesDaDisputa();
    const int n = static_cast<int>(opcoes.size());
    if (n == 0 || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Disputa);
        return;
    }
    selDisputa_ = std::clamp(selDisputa_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selDisputa_ = (selDisputa_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selDisputa_ = (selDisputa_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selDisputa_, n);
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    if (!mundo_.resolverDisputa(opcoes[selDisputa_].id)) return;
    fechar(Painel::Disputa);
    salvar();
}

// 1.38: o livro da família. A/D viram a página; na última, W/S escolhem entre seguir reinando e fundar outra dinastia
void WorldScene::entradaDinastia() {
    ke::Input& in = ctx_.app.input();
    if (livro_.empty() || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Dinastia);
        return;
    }
    const int n = static_cast<int>(livro_.size());
    const bool ultima = paginaLivro_ == n - 1;
    const int id = in.clicou(ke::BotaoMouse::Esquerdo) ? hud_.cliques.em(in.mouse()) : -1;
    const bool confirma = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE);
    int passo = 0;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT) || id == Hud::ID_PAGINA_ANTES) passo = -1;
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT) || id == Hud::ID_PAGINA_DEPOIS || (!ultima && confirma)) passo = 1;
    if (const int nova = std::clamp(paginaLivro_ + passo, 0, n - 1); nova != paginaLivro_) {
        paginaLivro_ = nova;
        selLivro_ = 0;
        ctx_.app.audio().tocar(ke::Som::Menu);
        return;  // as áreas de clique ainda são da página anterior
    }
    if (!ultima) return;
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP) || in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selLivro_ = 1 - selLivro_;
    const bool clique = listaComMouse(in, hud_.cliques, selLivro_, 2);
    if (!confirma && !clique) return;
    if (selLivro_ == 0) {
        fechar(Painel::Dinastia);
        hud_.aviso("O reinado continua. O livro fica guardado na Família (Y).", cor::ouro);
        return;
    }
    passoHeranca_ = selHeranca_ = selEspaco_ = 0;
    selRei_ = 0;
    confirmarEspaco_ = false;
    abrir(Painel::Heranca);
}

// O nome, a relíquia e o espaço. Esc volta um passo; um espaço ocupado pede o segundo E
void WorldScene::entradaHeranca() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        confirmarEspaco_ = false;
        if (--passoHeranca_ < 0) passoHeranca_ = 0, fechar(Painel::Heranca);
        return;
    }
    const auto levar = mundo_.reliquiasParaLevar();
    int& sel = passoHeranca_ == 0 ? selRei_ : passoHeranca_ == 1 ? selHeranca_ : selEspaco_;
    const int n = passoHeranca_ == 0 ? static_cast<int>(mundo_.reis().size()) : passoHeranca_ == 1 ? static_cast<int>(levar.size()) : static_cast<int>(espacos_.size());
    const int antes = sel;
    bool clique = false;
    if (n > 0) {
        sel = std::clamp(sel, 0, n - 1);
        if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) sel = (sel + n - 1) % n;
        if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) sel = (sel + 1) % n;
        clique = listaComMouse(in, hud_.cliques, sel, n);
    }
    if (sel != antes) confirmarEspaco_ = false;  // a confirmação era do outro espaço
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    ctx_.app.audio().tocar(ke::Som::Menu);
    if (passoHeranca_ < 2) {
        if (++passoHeranca_ < 2) return;
        // Os três espaços como estão agora; o cursor começa num vazio, se houver
        esperarGravacao();
        espacos_.clear();
        for (const char* s : SLOTS) espacos_.push_back({resumirSlot(*ctx_.saves, s).texto, s == ctx_.slot});
        const auto vazio = std::ranges::find_if(espacos_, [](const Hud::Espaco& e) { return e.texto.empty() && !e.atual; });
        selEspaco_ = vazio == espacos_.end() ? 0 : static_cast<int>(vazio - espacos_.begin());
        return;
    }
    const Hud::Espaco& e = espacos_[selEspaco_];
    if ((!e.texto.empty() || e.atual) && !confirmarEspaco_) {
        confirmarEspaco_ = true;
        return;
    }
    fundarDinastia(SLOTS[selEspaco_]);
}

// Esta partida fica salva; um espaço ocupado ganha uma cópia em Saves/Arquivo. Se algo falhar, nada muda
void WorldScene::fundarDinastia(const std::string& slot) {
    confirmarEspaco_ = false;
    const auto levar = mundo_.reliquiasParaLevar();
    const auto reis = mundo_.reis();
    const Heranca h = mundo_.prepararHeranca(selRei_ < static_cast<int>(reis.size()) ? reis[selRei_]->id : 0, selHeranca_ < static_cast<int>(levar.size()) ? levar[selHeranca_] : "");
    salvar();
    esperarGravacao();
    if (!gravouBem_) return;  // o aviso do erro já apareceu
    if (ctx_.saves->existe(slot)) {
        const std::string copia = ctx_.saves->arquivar(slot);
        if (copia.empty()) {
            hud_.aviso("Não consegui guardar uma cópia desse espaço. Nada foi substituído.", cor::ruim);
            return;
        }
        ke::log::info("{} guardado em Arquivo/{}", slot, copia);
    }
    ke::log::info("nova dinastia no espaço {}: {} ({})", slot, h.nome, h.reliquia.empty() ? "sem relíquia" : h.reliquia);
    ctx_.slot = slot;
    ctx_.app.cenas().trocar(std::make_unique<WorldScene>(ctx_, std::nullopt, h));
}

std::vector<std::string> WorldScene::opcoesObras() const {
    std::vector<std::string> v;
    const auto& grandes = ctx_.dados.chamados.obras;  // 1.36: as grandes obras só aparecem quando um reinado é chamado para elas
    for (const auto& id : ctx_.dados.ordemConstrucoes)
        if (const BuildingDef& d = ctx_.dados.construcoes.at(id); d.construivel && (mundo_.monumentoLiberado(d) || std::ranges::find(grandes, id) == grandes.end())) v.push_back(id);
    return v;
}

void WorldScene::entradaMenuObras() {
    ke::Input& in = ctx_.app.input();
    const auto opcoes = opcoesObras();
    const int n = static_cast<int>(opcoes.size());
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionouAcao("obras") || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::MenuObras);
        return;
    }
    // 1.30: grade. A/D andam uma obra (dando a volta); W/S mudam de fileira
    constexpr int COL = Hud::COLUNAS_OBRAS;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT)) selObra_ = (selObra_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT)) selObra_ = (selObra_ + 1) % n;
    if ((in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) && selObra_ >= COL) selObra_ -= COL;
    if ((in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) && selObra_ / COL < (n - 1) / COL) selObra_ = std::min(selObra_ + COL, n - 1);
    const bool clique = listaComMouse(in, hud_.cliques, selObra_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
        const BuildingDef& d = ctx_.dados.construcoes.at(opcoes[selObra_]);
        if (!mundo_.monumentoLiberado(d)) {
            hud_.aviso(d.requerTexto, cor::ruim);
        } else if (d.limite > 0 && mundo_.contarConstrucoes(d.id) >= d.limite) {
            hud_.aviso("O reino já tem o máximo desta construção.", cor::ruim);
        } else if (!mundo_.inventario.tem(d.nivel(1)->custo)) {
            hud_.aviso("Faltam recursos para " + d.nivel(1)->nome + ".", cor::ruim);
        } else {
            fechar(Painel::MenuObras);
            colocando_ = d.id;
        }
    }
}

glm::ivec2 WorldScene::tileFantasma() const {
    if (colocando_.empty()) return {0, 0};
    const glm::ivec2 t = ctx_.dados.construcoes.at(colocando_).tamanho;
    const glm::ivec2 p{static_cast<int>(mundo_.jogador.pos.x) / 16, static_cast<int>(mundo_.jogador.pos.y - 1) / 16};
    // A obra fica na frente do herói, com a porta (fileira de baixo + 1) livre
    switch (mundo_.jogador.dir) {
    case Direcao::Cima: return {p.x - t.x / 2, p.y - t.y - 1};
    case Direcao::Baixo: return {p.x - t.x / 2, p.y + 1};
    case Direcao::Esquerda: return {p.x - t.x - 1, p.y - t.y / 2};
    case Direcao::Direita: return {p.x + 2, p.y - t.y / 2};
    }
    return p;
}

void WorldScene::entradaColocacao() {
    ke::Input& in = ctx_.app.input();
    EntradaMundo e;
    if (in.segurando(SDL_SCANCODE_A) || in.segurando(SDL_SCANCODE_LEFT)) e.mover.x -= 1;
    if (in.segurando(SDL_SCANCODE_D) || in.segurando(SDL_SCANCODE_RIGHT)) e.mover.x += 1;
    if (in.segurando(SDL_SCANCODE_W) || in.segurando(SDL_SCANCODE_UP)) e.mover.y -= 1;
    if (in.segurando(SDL_SCANCODE_S) || in.segurando(SDL_SCANCODE_DOWN)) e.mover.y += 1;
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionouAcao("obras")) {
        colocando_.clear();
        return;
    }
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) ||
        in.clicou(ke::BotaoMouse::Esquerdo)) {
        if (!mundo_.construir(colocando_, tileFantasma()).empty()) colocando_.clear();
    }
    mundo_.passo(static_cast<float>(1.0 / 60.0), e);  // sem interagir: o E serve para confirmar
}

void WorldScene::entradaPainelReino() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionouAcao("reino") || in.pressionou(SDL_SCANCODE_E) || cliqueFecha(in, hud_.cliques))
        fechar(Painel::Reino);
    int imp = static_cast<int>(mundo_.estado.imposto);
    const int seta = in.clicou(ke::BotaoMouse::Esquerdo) ? hud_.cliques.em(in.mouse()) : -1;  // 200 = <, 201 = >
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT) || seta == 200) imp = std::max(0, imp - 1);
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT) || seta == 201) imp = std::min(2, imp + 1);
    if (imp != static_cast<int>(mundo_.estado.imposto)) {
        mundo_.estado.imposto = static_cast<Imposto>(imp);
        hud_.aviso(std::string("Impostos agora: ") + nomeImposto(mundo_.estado.imposto), cor::ouro);
    }
}

void WorldScene::entradaPainel() {
    ke::Input& in = ctx_.app.input();
    const auto opcoes = opcoesPainel();
    const int n = static_cast<int>(opcoes.size());
    selPainel_ = std::clamp(selPainel_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_Q) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Construcao);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selPainel_ = (selPainel_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selPainel_ = (selPainel_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selPainel_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
        const std::string& o = opcoes[selPainel_];
        if (o == "Reconstruir") {
            if (mundo_.melhorarConstrucao(painel_)) fechar(Painel::Construcao);
        } else if (o == "Dormir até amanhã") {
            fechar(Painel::Construcao);
            iniciarSono(false);
        } else if (o == "Forjar equipamento") {
            fechar(Painel::Construcao);
            abrir(Painel::Forja);
            selForja_ = 0;
        } else if (o.starts_with("Guarda Real")) {
            fechar(Painel::Construcao);
            abrir(Painel::Guarda);
            selGuarda_ = confirmarDispensa_ = 0;
        } else if (o.starts_with("Alas do castelo")) {
            fechar(Painel::Construcao);
            abrir(Painel::Alas);
            selAla_ = 0;
        } else if (o == "Brasão da linhagem") {
            fechar(Painel::Construcao);
            abrir(Painel::Brasao);
            selBrasao_ = 0;
            rascunho_ = mundo_.brasao;
        } else if (o == "Cozinhar") {
            fechar(Painel::Construcao);
            abrir(Painel::Cozinha);
            selCozinha_ = 0;
        } else if (o == "Abrir a guilda") {
            fechar(Painel::Construcao);
            abrir(Painel::Guilda);
            abaGuilda_ = selGuilda_ = passoExpedicao_ = 0;
        } else if (o.starts_with("Reparar portão")) {
            mundo_.repararPortao();  // o painel fica aberto (mostra a vida nova)
        } else if (o == "Negociar no mercado") {
            fechar(Painel::Construcao);
            abrirMercado(false, 0);
        } else {
            fechar(Painel::Construcao);
        }
    }
    mundo_.passo(static_cast<float>(1.0 / 60.0), {});  // o mundo segue vivo (tochas, era) com o herói parado
}

void WorldScene::entradaPausa() {
    if (telaOpcoes_.aberta()) {
        telaOpcoes_.entrada(ctx_);
        return;
    }
    ke::Input& in = ctx_.app.input();
    const int n = static_cast<int>(OPCOES_PAUSA.size());
    if (in.pressionou(SDL_SCANCODE_ESCAPE)) fechar(Painel::Pausa);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selPausa_ = (selPausa_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selPausa_ = (selPausa_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selPausa_, n);
    if (in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_SPACE) || clique) {
        const std::string& o = OPCOES_PAUSA[selPausa_];
        if (o == "Continuar") fechar(Painel::Pausa);
        else if (o == "Salvar") salvar();
        else if (o == "Opções") telaOpcoes_.abrirOpcoes();
        else if (o == "Controles") telaOpcoes_.abrirControles();
        else if (o == "Voltar ao título") {
            salvar();
            ctx_.app.cenas().trocar(std::make_unique<TitleScene>(ctx_));
        } else {
            salvar();
            ctx_.app.parar();
        }
    }
}

void WorldScene::entradaDialogo(float dt) {
    ke::Input& in = ctx_.app.input();
    const int tamanho = Hud::tamanhoUtf8(conversa_->falas[linhaFala_]);
    letras_ = std::min(static_cast<float>(tamanho), letras_ + dt * ctx_.opcoes.letrasPorSegundo());
    // Fase 15: F (ou clique na dica) dá o presente sem encerrar a conversa
    if (!conversa_->presente.empty() &&
        (in.pressionouAcao("presente") || (in.clicou(ke::BotaoMouse::Esquerdo) && hud_.cliques.em(in.mouse()) == 600))) {
        darPresenteNaConversa();
        mundo_.passo(dt, {});
        return;
    }
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_SPACE) || in.pressionou(SDL_SCANCODE_RETURN) ||
        in.pressionou(SDL_SCANCODE_ESCAPE) || in.clicou(ke::BotaoMouse::Esquerdo)) {
        if (letras_ < tamanho && !in.pressionou(SDL_SCANCODE_ESCAPE)) {
            letras_ = static_cast<float>(tamanho);  // primeiro toque: mostra a fala inteira
        } else if (linhaFala_ + 1 < static_cast<int>(conversa_->falas.size()) && !in.pressionou(SDL_SCANCODE_ESCAPE)) {
            ++linhaFala_;
            letras_ = 0.0f;
        } else {
            mundo_.encerrarConversa(conversa_->npc);
            if (conversa_->loja && !in.pressionou(SDL_SCANCODE_ESCAPE)) {  // o mercador abre a banca
                loja_ = conversa_->npc, abrir(Painel::Loja);
                selLoja_ = 0;
            }
            fechar(Painel::Conversa);
        }
    }
    mundo_.passo(dt, {});
}

void WorldScene::darPresenteNaConversa() {
    if (!mundo_.darPresente(conversa_->npc)) return;
    conversa_->coracoes = mundo_.coracoesDe(conversa_->npc);
    conversa_->presente.clear();  // um presente por dia
}

void WorldScene::entradaCozinha() {
    ke::Input& in = ctx_.app.input();
    const auto& receitas = ctx_.dados.cotidiano.receitas;
    const int n = static_cast<int>(receitas.size());
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_Q) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Cozinha);
        return;
    }
    // Botão "comer" (id 500) antes da lista, para o clique nele não cozinhar
    if (in.pressionouAcao("presente") || (in.clicou(ke::BotaoMouse::Esquerdo) && hud_.cliques.em(in.mouse()) == 500)) {
        mundo_.comerPrato(receitas[selCozinha_].id);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selCozinha_ = (selCozinha_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selCozinha_ = (selCozinha_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selCozinha_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)
        mundo_.cozinhar(receitas[selCozinha_].id);
}

void WorldScene::fechar(Painel p) {
    std::erase(pilha_, p);
    switch (p) {  // o conteúdo do painel some junto (ninguém lê um painel fechado por engano)
    case Painel::Construcao: painel_.clear(); break;
    case Painel::Leitura: leitura_.clear(); break;
    case Painel::Loja: loja_.clear(); break;
    case Painel::Escolha: escolha_.clear(); break;
    case Painel::Conversa: conversa_.reset(); break;
    default: break;
    }
}

void WorldScene::entradaFicha() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_SPACE) || in.pressionou(SDL_SCANCODE_RETURN) ||
        cliqueFecha(in, hud_.cliques) || (in.clicou(ke::BotaoMouse::Esquerdo) && hud_.cliques.em(in.mouse()) == Cliques::PAINEL))
        fechar(Painel::Ficha);
}

void WorldScene::entradaVizinhos() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("vizinhos") || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Vizinhos);
        return;
    }
    // 1.39: A/D ou clique troca de povo; W/S escolhe o que fazer com ele
    const auto povos = mundo_.povosConhecidos();
    const int np = static_cast<int>(povos.size());
    if (np == 0) return;
    int k = static_cast<int>(std::ranges::find(povos, povoVizinhos_, &FaccaoDef::id) - povos.begin());
    if (k >= np) k = 0;
    const int antes = k;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT)) k = (k + np - 1) % np;
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT)) k = (k + 1) % np;
    if (in.clicou(ke::BotaoMouse::Esquerdo))
        if (const int id = hud_.cliques.em(in.mouse()) - Hud::ID_LUGAR; id >= 0 && id < np) k = id;
    povoVizinhos_ = povos[k]->id;
    if (k != antes) {
        selVizinhos_ = 0;
        return;  // as áreas de clique ainda são do povo anterior
    }
    const auto acoes = hud_.acoesVizinhos(povoVizinhos_);
    const int n = static_cast<int>(acoes.size());
    if (n == 0) return;
    selVizinhos_ = std::clamp(selVizinhos_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selVizinhos_ = (selVizinhos_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selVizinhos_ = (selVizinhos_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selVizinhos_, n);
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    const std::string& a = acoes[selVizinhos_];
    const std::string id = a.substr(2);
    if (a.starts_with("p:")) {
        mundo_.agirNoPovo(id, povoVizinhos_);
    } else if (a.starts_with("t:")) {
        if (mundo_.tratados.contains(id)) mundo_.romperTratado(id);
        else mundo_.assinarTratado(id);
    } else if (!mundo_.missoes.contains(id)) {
        mundo_.aceitarMissaoFaccao(id);
    }
}

void WorldScene::abrirMercado(bool corvin, int aba) {
    abrir(Painel::Mercado);
    mercadoCorvin_ = corvin;
    abaMercado_ = corvin ? aba : 0;
    selMercado_ = rolagemMercado_ = 0;
}

// Fase 20: W/S escolhe; E compra (no Corvin, vende) e Q vende; o mouse clica nos botões de cada linha
void WorldScene::entradaMercado() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Mercado);
        return;
    }
    const int id = hud_.cliques.em(in.mouse());
    const bool clicou = in.clicou(ke::BotaoMouse::Esquerdo);
    const bool confirmar = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE);
    if (mercadoCorvin_) {
        const bool troca = in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_LEFT) || in.pressionou(SDL_SCANCODE_RIGHT);
        if (troca || (clicou && (id == 900 || id == 901))) {
            abaMercado_ = troca ? 1 - abaMercado_ : id - 900;
            selMercado_ = rolagemMercado_ = 0;
            return;
        }
    }
    if (mercadoCorvin_ && abaMercado_ == 1) {
        const auto& encs = ctx_.dados.mercado.encomendas;
        const int n = static_cast<int>(encs.size());
        if (n == 0) return;
        if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selMercado_ = (selMercado_ + n - 1) % n;
        if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selMercado_ = (selMercado_ + 1) % n;
        const bool clique = listaComMouse(in, hud_.cliques, selMercado_, n);
        if (confirmar || clique) mundo_.encomendar(encs[selMercado_].id);
        return;
    }
    const auto bens = mundo_.bensNoMercado(mercadoCorvin_);
    const int n = static_cast<int>(bens.size());
    if (n == 0) return;
    selMercado_ = std::clamp(selMercado_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selMercado_ = (selMercado_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selMercado_ = (selMercado_ + 1) % n;
    bool comprar = false, vender = false;
    if (id >= 0 && id < 2 * n) {
        if (in.mouseMoveu() || clicou) selMercado_ = id / 2;
        if (clicou) (id % 2 == 0 ? comprar : vender) = true;
    } else if (id >= 2000 && id < 2000 + n && (in.mouseMoveu() || clicou)) {
        selMercado_ = id - 2000;
    }
    if (confirmar) (mercadoCorvin_ ? vender : comprar) = true;
    if (in.pressionou(SDL_SCANCODE_Q) && !mercadoCorvin_) vender = true;
    // A rolagem segue a escolha
    rolagemMercado_ = std::clamp(rolagemMercado_, std::max(0, selMercado_ - Hud::linhasMercado() + 1), selMercado_);
    const std::string bem = bens[selMercado_]->id;
    if (comprar && !mercadoCorvin_) mundo_.comprarNoMercado(bem);
    if (vender) mundo_.venderNoMercado(bem, mercadoCorvin_);
}

void WorldScene::entradaPovo() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("povo") || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Povo);
        return;
    }
    const int n = static_cast<int>(mundo_.povo.size());
    if (n == 0) return;
    const int visiveis = Hud::linhasPovo();
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selPovo_ = std::max(0, selPovo_ - 1);
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selPovo_ = std::min(n - 1, selPovo_ + 1);
    if (in.roda() > 0.0f) rolagemPovo_ = std::max(0, rolagemPovo_ - 3);
    if (in.roda() < 0.0f) rolagemPovo_ = std::min(std::max(0, n - visiveis), rolagemPovo_ + 3);
    // A seleção arrasta a rolagem; o mouse escolhe a linha (ids = índice no povo)
    if (selPovo_ < rolagemPovo_) rolagemPovo_ = selPovo_;
    if (selPovo_ >= rolagemPovo_ + visiveis) rolagemPovo_ = selPovo_ - visiveis + 1;
    const int id = hud_.cliques.em(in.mouse());
    bool abrirFicha = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE);
    if (id >= 0 && id < n) {
        if (in.mouseMoveu()) selPovo_ = id;
        if (in.clicou(ke::BotaoMouse::Esquerdo)) selPovo_ = id, abrirFicha = true;
    }
    if (abrirFicha) {
        fichaId_ = mundo_.povo[selPovo_].id;
        abrir(Painel::Ficha);
    }
}

void WorldScene::desenharClima(ke::Renderer2D& r) {
    const TempoDef& t = mundo_.tempoAqui();
    if (t.particulas <= 0) return;
    const bool magica = mundo_.eraEm(mundo_.jogador.pos) >= 3;  // na Alta Fantasia a chuva é de luz e a neve brilha
    const bool neve = t.id == "neve";
    if (magica) r.definirMistura(ke::Mistura::Aditiva);
    for (int i = 0; i < t.particulas; ++i) {
        const float s1 = std::fmod(i * 0.6180339f, 1.0f), s2 = std::fmod(i * 0.4142135f + 0.3f, 1.0f);
        if (neve) {
            const float y = std::fmod(s2 * 370.0f + tempo_ * (16.0f + 12.0f * s1), 370.0f) - 5.0f;
            const float x = std::fmod(s1 * 640.0f + std::sin(tempo_ * 1.3f + i) * 6.0f + std::fmod(tempo_ * 5.0f, 640.0f) + 640.0f, 640.0f);
            r.retangulo(glm::floor(glm::vec2{x, y}), {2, 2}, magica ? glm::vec4(0.7f, 0.9f, 1.0f, 0.8f) : glm::vec4(0.95f, 0.97f, 1.0f, 0.85f));
        } else {
            const float vel = t.raios ? 430.0f : 300.0f;
            const float y = std::fmod(s2 * 390.0f + tempo_ * vel, 390.0f) - 10.0f;
            const float x = std::fmod(s1 * 700.0f + 700.0f - std::fmod(tempo_ * vel * 0.25f, 700.0f), 700.0f) - 30.0f;
            const glm::vec4 c = magica ? (i % 2 ? glm::vec4(1.0f, 0.85f, 0.4f, 0.7f) : glm::vec4(0.5f, 0.9f, 1.0f, 0.7f)) : glm::vec4(0.65f, 0.75f, 0.95f, 0.45f);
            r.retangulo(glm::floor(glm::vec2{x, y}), {1, 5}, c);
        }
    }
    if (magica) r.definirMistura(ke::Mistura::Normal);
}

void WorldScene::entradaMensagens() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("mensagens") || in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_E) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Mensagens);
        return;
    }
    const int n = static_cast<int>(hud_.historico().size());
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP) || in.roda() > 0.0f) rolagemMensagens_ = std::max(0, rolagemMensagens_ - 1);
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN) || in.roda() < 0.0f) rolagemMensagens_ = std::min(std::max(0, n - 1), rolagemMensagens_ + 1);
}

void WorldScene::entradaAlas() {
    ke::Input& in = ctx_.app.input();
    const auto& alas = ctx_.dados.castelo.alas;
    const int n = static_cast<int>(alas.size());
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_Q) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Alas);
        return;
    }
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selAla_ = (selAla_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selAla_ = (selAla_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selAla_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)
    {
        // Fase 20: a ala já erguida faz a sua ação; senão, E ergue
        const AlaDef& a = alas[selAla_];
        if (a.acao && std::ranges::find(mundo_.alas, a.id) != mundo_.alas.end()) mundo_.agirAla(a.id);
        else mundo_.erguerAla(a.id);
    }
}

void WorldScene::entradaBrasao() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_Q) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Brasao);  // cancelar: o rascunho se perde
        return;
    }
    const DadosCastelo& dc = ctx_.dados.castelo;
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selBrasao_ = (selBrasao_ + LINHAS_BRASAO - 1) % LINHAS_BRASAO;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selBrasao_ = (selBrasao_ + 1) % LINHAS_BRASAO;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT)) girarPeca(dc, rascunho_, selBrasao_, -1);
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT)) girarPeca(dc, rascunho_, selBrasao_, 1);
    // Mouse: setas (700+linha volta, 720+linha avança), linha escolhe, "Salvar" (800) grava
    const int id = hud_.cliques.em(in.mouse());
    bool salvar = in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE);
    if (in.clicou(ke::BotaoMouse::Esquerdo)) {
        if (id >= 700 && id < 700 + LINHAS_BRASAO) selBrasao_ = id - 700, girarPeca(dc, rascunho_, selBrasao_, -1);
        else if (id >= 720 && id < 720 + LINHAS_BRASAO) selBrasao_ = id - 720, girarPeca(dc, rascunho_, selBrasao_, 1);
        else if (id >= 0 && id < LINHAS_BRASAO) selBrasao_ = id;
        else if (id == 800) salvar = true;
    } else if (in.mouseMoveu() && id >= 0 && id < LINHAS_BRASAO) {
        selBrasao_ = id;
    }
    if (salvar) {
        mundo_.definirBrasao(rascunho_);
        fechar(Painel::Brasao);
    }
}

void WorldScene::iniciarSono(bool desmaio) {
    transicao_ = 0.0f;
    desmaio_ = desmaio;
    derrota_ = false;
}

void WorldScene::poeira(glm::vec2 c, glm::vec2 meia, int n, glm::vec4 corBase) {
    std::uniform_real_distribution<float> u(-1.0f, 1.0f), v(0.4f, 1.0f);
    for (int i = 0; i < n; ++i) {
        ke::Particula p;
        p.pos = c + glm::vec2(u(rng_) * meia.x, u(rng_) * meia.y);
        p.vel = {u(rng_) * 30.0f, -v(rng_) * 30.0f};
        p.cor = corBase * glm::vec4(glm::vec3(v(rng_)), 1.0f);
        p.vida = p.vidaMax = 0.5f + v(rng_) * 0.6f;
        p.tamanho = v(rng_) > 0.7f ? 2.0f : 1.0f;
        p.gravidade = 60.0f;
        p.atrito = 2.5f;
        part_.emitir(p);
    }
}

void WorldScene::tratarEventos() {
    ke::AudioDevice& som = ctx_.app.audio();
    for (const EventoJogo& e : mundo_.tirarEventos()) {
        // Som de cada acontecimento
        switch (e.tipo) {
        case EventoJogo::Tipo::Golpe:
        case EventoJogo::Tipo::Ataque: som.tocar(ke::Som::Golpe); break;
        case EventoJogo::Tipo::GolpeCarregado: som.tocar(ke::Som::Golpe), som.tocar(ke::Som::Acerto); break;  // 1.16
        case EventoJogo::Tipo::Esquivou: som.tocar(ke::Som::Menu); break;
        case EventoJogo::Tipo::Tiro: som.tocar(ke::Som::Magia); break;
        case EventoJogo::Tipo::ChefePrepara: som.tocar(ke::Som::Magia); break;  // 1.19
        case EventoJogo::Tipo::GolpeChefe: som.tocar(ke::Som::Construir), som.tocar(ke::Som::Dano); break;
        case EventoJogo::Tipo::Cambaleou: som.tocar(ke::Som::Acerto); break;
        case EventoJogo::Tipo::AcertouInimigo: som.tocar(ke::Som::Acerto); break;
        case EventoJogo::Tipo::Ganhou:
        case EventoJogo::Tipo::InimigoDerrotado: som.tocar(e.recurso == "ouro" ? ke::Som::Moeda : ke::Som::Coleta); break;
        case EventoJogo::Tipo::Construiu:
        case EventoJogo::Tipo::ObraIniciada:
        case EventoJogo::Tipo::Forjou: som.tocar(ke::Som::Construir); break;
        case EventoJogo::Tipo::HeroiFerido: som.tocar(ke::Som::Dano); break;
        case EventoJogo::Tipo::EraMudou:
        case EventoJogo::Tipo::Titulo:
        case EventoJogo::Tipo::EventoRaro:
        case EventoJogo::Tipo::Festival:
        case EventoJogo::Tipo::Transformou:
        case EventoJogo::Tipo::MissaoConcluida: som.tocar(ke::Som::Magia); break;
        case EventoJogo::Tipo::AbrirConversa:
        case EventoJogo::Tipo::AbrirConstrucao:
        case EventoJogo::Tipo::LerPista:
        case EventoJogo::Tipo::AbrirEscolha:
        case EventoJogo::Tipo::MissaoNova: som.tocar(ke::Som::Menu); break;
        default: break;
        }
        switch (e.tipo) {
        case EventoJogo::Tipo::Golpe: {
            const bool arvore = e.alvo == "arvore";
            poeira(e.pos, {4, 3}, 7, arvore ? glm::vec4(0.42f, 0.33f, 0.24f, 1) : glm::vec4(0.55f, 0.53f, 0.5f, 1));
            cam_.tremor = std::max(cam_.tremor, 1.2f);
            break;
        }
        case EventoJogo::Tipo::Esgotou:
            if (e.alvo == "purificou" || e.alvo == "purificar") poeira(e.pos - glm::vec2(0, 6), {7, 7}, 24, {0.75f, 1.0f, 0.8f, 1});  // sopro de luz
            else if (e.alvo == "pacto") poeira(e.pos, {12, 14}, 60, {0.9f, 0.35f, 0.15f, 1});
            else if (e.alvo == "derrotar") poeira(e.pos, {12, 14}, 60, {0.45f, 0.42f, 0.4f, 1});
            else if (e.alvo == "entulho") poeira(e.pos, {9, 7}, 40, {0.5f, 0.45f, 0.38f, 1}), cam_.tremor = 2.0f;
            else poeira(e.pos, {7, 5}, 16, {0.38f, 0.34f, 0.3f, 1});
            break;
        case EventoJogo::Tipo::Ganhou:
            textoFlutuante(e.pos - glm::vec2(0, 14), std::format("+{} {}", e.quantidade, ctx_.dados.nomeRecurso(e.recurso)), cor::ouro);
            hud_.pulsar(e.recurso);
            break;
        case EventoJogo::Tipo::AbrirConstrucao:
            painel_ = e.alvo, abrir(Painel::Construcao);
            selPainel_ = 0;
            break;
        case EventoJogo::Tipo::Construiu: {
            if (const BuildingData* b = mundo_.reino.construcao(e.alvo)) {
                const ke::AABB c = mundo_.caixaConstrucao(*b);
                poeira((c.min + c.max) * 0.5f, (c.max - c.min) * 0.55f, 120, {0.6f, 0.56f, 0.5f, 1});
            }
            flash_ = 1.0f;
            cam_.tremor = 3.0f;
            hud_.aviso(e.texto + "!", cor::ouro);
            ke::log::info("construção {} subiu para o nível {} ({})", e.alvo, e.quantidade, e.texto);
            salvar();  // salvamento automático após cada obra
            break;
        }
        case EventoJogo::Tipo::Aviso: hud_.aviso(e.texto, e.alvo == "bom" ? cor::bom : cor::ruim); break;
        case EventoJogo::Tipo::AbrirConversa:
            conversa_ = mundo_.conversar(e.alvo), abrir(Painel::Conversa);
            linhaFala_ = 0;
            letras_ = 0.0f;
            break;
        case EventoJogo::Tipo::Desmaiou:
            hud_.aviso("Você não aguenta mais ficar de pé...", cor::ruim);
            iniciarSono(true);
            break;
        case EventoJogo::Tipo::NovoDia:
            hud_.aviso(e.texto, cor::ouro);
            if (e.alvo == "desmaio")
                hud_.aviso(e.quantidade > 0 ? std::format("Acordou em casa, dolorido. Faltam {} de ouro.", e.quantidade)
                                            : "Acordou em casa, dolorido e confuso.",
                           cor::ruim);
            ke::log::info("novo dia: {}{} | povo {} | felicidade {:.0f}", e.texto, e.alvo == "desmaio" ? " (desmaio)" : "",
                          mundo_.estado.populacao, mundo_.estado.felicidade);
            abrir(Painel::Relatorio);  // relatório da manhã
            salvar();           // salvamento automático a cada manhã
            break;
        // 1.16: combate com escolhas
        case EventoJogo::Tipo::Esquivou:
            if (e.alvo == "desviou") textoFlutuante(e.pos - glm::vec2(0, 26), "Esquivou!", {0.7f, 0.95f, 1.0f, 1});
            else poeira(e.pos, {6, 3}, 6, {0.5f, 0.45f, 0.4f, 0.7f});
            break;
        case EventoJogo::Tipo::Queimou: textoFlutuante(e.pos, std::to_string(e.quantidade), {1.0f, 0.55f, 0.2f, 1}); break;
        case EventoJogo::Tipo::FaseChefe:
            hud_.aviso(e.texto, cor::ruim);
            cam_.tremor = std::max(cam_.tremor, 4.0f);
            break;
        // 1.19: o chefe que cambaleia (a postura quebrou) e o golpe em área que cai
        case EventoJogo::Tipo::Cambaleou: textoFlutuante(e.pos - glm::vec2(0, 14), "Cambaleou!", {1.0f, 0.9f, 0.4f, 1}); break;
        case EventoJogo::Tipo::GolpeChefe: {
            cam_.tremor = std::max(cam_.tremor, 5.0f);
            const float raio = static_cast<float>(e.quantidade);
            poeira(e.pos, {raio, raio * 0.5f}, 36, {0.55f, 0.45f, 0.38f, 0.9f});
            break;
        }
        case EventoJogo::Tipo::GolpeCarregado:
            cam_.tremor = std::max(cam_.tremor, 2.5f);
            [[fallthrough]];
        case EventoJogo::Tipo::Ataque: {
            // Rastro do golpe: um leque de faíscas claras na frente do herói
            std::uniform_real_distribution<float> u(-1.0f, 1.0f);
            for (int i = 0; i < 10; ++i) {
                ke::Particula p;
                p.pos = e.pos + glm::vec2(u(rng_) * 8.0f, u(rng_) * 6.0f);
                p.vel = vetor(mundo_.jogador.dir) * 40.0f + glm::vec2(u(rng_), u(rng_)) * 20.0f;
                p.cor = {0.9f, 0.92f, 1.0f, 0.8f};
                p.vida = p.vidaMax = 0.16f;
                p.aditiva = true;
                part_.emitir(p);
            }
            break;
        }
        case EventoJogo::Tipo::AcertouInimigo:
            textoFlutuante(e.pos - glm::vec2(0, 8), std::to_string(e.quantidade), {1.0f, 0.95f, 0.7f, 1});
            poeira(e.pos, {4, 4}, 8, {0.25f, 0.2f, 0.3f, 1});
            cam_.tremor = std::max(cam_.tremor, 1.6f);
            break;
        case EventoJogo::Tipo::InimigoDerrotado:
            poeira(e.pos - glm::vec2(0, 6), {7, 7}, 26, {0.2f, 0.16f, 0.26f, 1});
            textoFlutuante(e.pos - glm::vec2(0, 20), std::format("+{} Ouro", e.quantidade), cor::ouro);
            hud_.pulsar("ouro");
            if (ctx_.dados.inimigos.at(e.alvo).chefe) {
                hud_.aviso(e.texto + " foi derrotado!", cor::ouro);
                flash_ = 1.0f;
                cam_.tremor = 4.0f;
            }
            break;
        case EventoJogo::Tipo::HeroiFerido:
            feridoFlash_ = 0.5f;
            cam_.tremor = std::max(cam_.tremor, 2.5f);
            textoFlutuante(e.pos - glm::vec2(0, 26), std::format("-{}", e.quantidade), cor::ruim);
            break;
        case EventoJogo::Tipo::HeroiDerrotado:
            hud_.aviso("Suas forças acabaram...", cor::ruim);
            transicao_ = 0.0f;
            desmaio_ = true;
            derrota_ = true;
            break;
        case EventoJogo::Tipo::MudouRegiao:
            nomeRegiao_ = e.texto;
            tituloRegiao_ = 2.5f;
            flash_ = 0.0f;
            cam_.limite = mundo_.tamanhoPixels();
            cam_.posicionar(mundo_.jogador.pos - glm::vec2(0, 10));
            part_.limpar();
            ceu_.limpar();
            ke::log::info("entrou em {}", e.alvo);
            break;
        case EventoJogo::Tipo::MissaoNova: hud_.aviso("Nova missão: " + e.texto + " (L para ver)", cor::ouro); break;
        case EventoJogo::Tipo::MissaoConcluida:
            hud_.aviso("Missão cumprida: " + e.texto + "!", cor::bom);
            if (!e.recurso.empty()) hud_.aviso("Recebeu: " + ctx_.dados.equipamentos.at(e.recurso).nome, cor::ouro);
            flash_ = 0.6f;
            ke::log::info("missão concluída: {}", e.alvo);
            break;
        case EventoJogo::Tipo::Comeu:
            if (e.quantidade > 0) textoFlutuante(e.pos - glm::vec2(0, 26), std::format("+{} vida", e.quantidade), cor::bom);
            som.tocar(ke::Som::Coleta);
            break;
        // ---------- Fase 18: o povo com nome ----------
        case EventoJogo::Tipo::AbrirAudiencia:  // 1.39
            if (audiencia_ = e.recurso == "lider" ? mundo_.audienciaDoLider() : mundo_.audiencia(); !audiencia_.povo.empty()) {
                despediuSe_ = false;
                respostaAudiencia_.clear();
                selAudiencia_ = 0;
                abrir(Painel::Audiencia);
                som.tocar(ke::Som::Menu);
            }
            break;
        case EventoJogo::Tipo::AbrirFicha:
            if (mundo_.habitante(e.quantidade)) {
                fichaId_ = e.quantidade;
                abrir(Painel::Ficha);
                som.tocar(ke::Som::Menu);
            }
            break;
        // ---------- Fase 16: o castelo e o brasão ----------
        case EventoJogo::Tipo::AlaErguida:
            hud_.aviso("Ala erguida: " + e.texto + "!", cor::ouro);
            if (const BuildingData* b = mundo_.reino.construcao("castelo")) {
                const ke::AABB c = mundo_.caixaConstrucao(*b);
                poeira((c.min + c.max) * 0.5f, (c.max - c.min) * 0.5f, 80, {0.6f, 0.56f, 0.5f, 1});
            }
            flash_ = std::max(flash_, 0.5f);
            cam_.tremor = std::max(cam_.tremor, 2.0f);
            som.tocar(ke::Som::Construir);
            ke::log::info("ala do castelo: {}", e.alvo);
            salvar();
            break;
        case EventoJogo::Tipo::BrasaoNovo:
            hud_.aviso("Novo brasão: " + e.texto + ".", cor::ouro);
            flash_ = std::max(flash_, 0.4f);
            som.tocar(ke::Som::Magia);
            ke::log::info("brasão: {}", e.texto);
            salvar();
            break;
        // ---------- Fase 15: vida cotidiana ----------
        case EventoJogo::Tipo::AbrirCozinha:
            abrir(Painel::Cozinha);
            selCozinha_ = 0;
            som.tocar(ke::Som::Menu);
            break;
        case EventoJogo::Tipo::Mordida:
            if (e.alvo == "mordeu") {
                textoFlutuante(e.pos - glm::vec2(0, 12), "!", cor::ouro);
                hud_.aviso(e.texto, cor::ouro);
                som.tocar(ke::Som::Acerto);
                poeira(e.pos, {3, 1}, 8, {0.7f, 0.85f, 1.0f, 1});  // respingo
            } else {
                hud_.aviso(e.texto, cor::texto);
                poeira(e.pos, {2, 1}, 5, {0.7f, 0.85f, 1.0f, 1});
            }
            break;
        case EventoJogo::Tipo::Presente:
            hud_.aviso(e.texto, e.quantidade > 0 ? cor::ouro : cor::bom);
            textoFlutuante(mundo_.jogador.pos - glm::vec2(0, 30), e.quantidade > 0 ? "++ amizade" : "+ amizade", cor::bom);
            som.tocar(ke::Som::Magia);
            ke::log::info("presente: {} para {}{}", e.recurso, e.alvo, e.quantidade > 0 ? " (favorito)" : "");
            break;
        case EventoJogo::Tipo::Carinho:
            if (e.recurso == "regou") poeira(e.pos - glm::vec2(0, 4), {6, 2}, 14, {0.45f, 0.65f, 0.95f, 1});
            else if (e.recurso == "plantou") poeira(e.pos - glm::vec2(0, 2), {5, 2}, 12, {0.42f, 0.3f, 0.2f, 1});
            else textoFlutuante(e.pos, "+ carinho", cor::bom), poeira(e.pos, {4, 3}, 10, {1.0f, 0.55f, 0.65f, 1});
            som.tocar(e.recurso == "carinho" ? ke::Som::Menu : ke::Som::Coleta);
            break;
        case EventoJogo::Tipo::EraMudou:
            nomeEra_ = e.texto;
            eraAnunciada_ = std::clamp(e.quantidade, 0, 3);
            tituloEra_ = 5.0f;
            flash_ = 1.0f;
            cam_.tremor = 2.0f;
            ke::log::info("o reino entrou em uma nova era: {}", e.texto);
            break;
        case EventoJogo::Tipo::Forjou:
            hud_.aviso("Forjado: " + e.texto + "!", cor::ouro);
            cam_.tremor = 1.5f;
            break;
        case EventoJogo::Tipo::ObraIniciada: {
            if (const BuildingData* b = mundo_.reino.construcao(e.alvo)) {
                const ke::AABB c = mundo_.caixaConstrucao(*b);
                poeira((c.min + c.max) * 0.5f, (c.max - c.min) * 0.5f, 60, {0.5f, 0.42f, 0.32f, 1});
            }
            cam_.tremor = 2.0f;
            hud_.aviso("Obra iniciada: " + e.texto + ". Fica pronta amanhã.", cor::ouro);
            ke::log::info("obra iniciada: {} ({})", e.alvo, e.texto);
            break;
        }
        case EventoJogo::Tipo::Cronica:
            hud_.aviso("Nova página nas Crônicas (C para ler)", cor::ouro);
            ke::log::info("crônica [{}]: {}", e.alvo, e.texto);
            break;
        case EventoJogo::Tipo::Titulo:
            nomeTitulo_ = e.texto;
            tituloNovo_ = 4.5f;
            flash_ = std::max(flash_, 0.6f);
            ke::log::info("novo título: {}", e.texto);
            break;
        case EventoJogo::Tipo::LerPista:
            leitura_ = e.alvo, abrir(Painel::Leitura);
            ke::log::info("fragmento lido: {}", e.alvo);
            break;
        case EventoJogo::Tipo::EventoRaro:
            hud_.aviso(e.texto, e.alvo == "lua_sangue" ? cor::ruim : cor::ouro);
            flash_ = std::max(flash_, 0.3f);
            if (const EventoDef* ev = mundo_.eventoHoje(); ev && ev->id == e.alvo) cartao_ = {"evento_" + ev->id, ev->nome, "", 6.0f};
            ke::log::info("acontecimento: {}", e.alvo);
            break;
        case EventoJogo::Tipo::Festival:
            hud_.aviso(e.texto, cor::ouro);
            flash_ = std::max(flash_, 0.4f);
            cartao_ = {"festival", ctx_.dados.estacoes.festival.nome, "", 6.0f};
            ke::log::info("festival começou (dia {})", mundo_.relogio.dia);
            break;
        case EventoJogo::Tipo::Cartao:
            cartao_ = {e.alvo, e.texto, e.recurso, 6.0f};
            break;
        case EventoJogo::Tipo::AbrirEscolha:
            if (ctx_.dados.escolhas.contains(e.alvo)) {
                escolha_ = e.alvo, abrir(Painel::Escolha);
                selEscolha_ = 0;
                cam_.tremor = std::max(cam_.tremor, 2.5f);
                ke::log::info("escolha aberta: {}", e.alvo);
            }
            break;
        case EventoJogo::Tipo::Decidiu:
            hud_.aviso("Decidido: " + e.texto, cor::ouro);
            flash_ = std::max(flash_, 0.3f);
            som.tocar(ke::Som::Construir);
            ke::log::info("decisão do conselho: {} -> {}", e.alvo, e.recurso);
            salvar();
            break;
        case EventoJogo::Tipo::Nomeou:
            hud_.aviso(e.texto, cor::ouro);
            som.tocar(ke::Som::Magia);
            ke::log::info("conselho: {} no cargo {}", e.recurso, e.alvo);
            break;
        // ---------- Fase 14: a guilda ----------
        case EventoJogo::Tipo::Partiu:
            hud_.aviso(e.texto, cor::ouro);
            som.tocar(ke::Som::Menu);
            ke::log::info("expedição: {} ({} dias)", e.alvo, e.quantidade);
            salvar();
            break;
        case EventoJogo::Tipo::Reliquia:
            hud_.aviso(e.recurso == "nova" ? "Nova relíquia: " + e.texto + "!" : e.texto,
                       e.recurso == "maldicao" ? cor::ruim : e.recurso == "purificada" ? cor::bom : cor::ouro);
            som.tocar(e.recurso == "maldicao" ? ke::Som::Dano : ke::Som::Magia);
            if (e.recurso == "maldicao") cam_.tremor = std::max(cam_.tremor, 2.0f), feridoFlash_ = 0.4f;
            ke::log::info("relíquia {}: {}", e.alvo, e.recurso);
            salvar();
            break;
        // ---------- Fase 13: a batalha no portão ----------
        case EventoJogo::Tipo::HordaChegou:
            nomeRegiao_ = "A horda chegou!";
            tituloRegiao_ = 3.0f;
            hud_.aviso(e.texto, cor::ruim);
            cam_.tremor = std::max(cam_.tremor, 3.0f);
            som.tocar(ke::Som::Dano);
            ke::log::info("horda: {} criaturas no portão (dia {})", e.quantidade, mundo_.relogio.dia);
            break;
        case EventoJogo::Tipo::Flecha: {
            // Rastro da flecha: pontinhos claros da torre até a criatura
            const glm::vec2 d = e.ate - e.pos;
            for (int i = 0; i < 10; ++i) {
                ke::Particula p;
                p.pos = e.pos + d * (i / 10.0f);
                p.vel = glm::normalize(d + glm::vec2(0.001f)) * 30.0f;
                p.cor = {1.0f, 0.9f, 0.6f, 0.9f};
                p.vida = p.vidaMax = 0.08f + i * 0.02f;
                p.aditiva = true;
                part_.emitir(p);
            }
            break;
        }
        case EventoJogo::Tipo::PortaoGolpeado:
            poeira(e.pos, {3, 6}, 6, {0.45f, 0.36f, 0.26f, 1});
            if (std::abs(e.pos.x - mundo_.jogador.pos.x) < 200.0f) {
                cam_.tremor = std::max(cam_.tremor, 0.8f);
                som.tocar(ke::Som::Golpe);
            }
            break;
        case EventoJogo::Tipo::PortaoCaiu:
            poeira(e.pos, {8, 16}, 60, {0.4f, 0.32f, 0.24f, 1});
            cam_.tremor = 4.0f;
            flash_ = std::max(flash_, 0.4f);
            hud_.aviso(e.texto, cor::ruim);
            som.tocar(ke::Som::Dano);
            break;
        case EventoJogo::Tipo::Saque:
            textoFlutuante(e.pos - glm::vec2(0, 20), "Saque!", cor::ruim);
            hud_.aviso(e.texto, cor::ruim);
            hud_.pulsar("comida");
            hud_.pulsar("ouro");
            break;
        case EventoJogo::Tipo::SoldadoCaiu:
            hud_.aviso(e.texto, cor::ruim);
            poeira(e.pos, {5, 6}, 14, {0.3f, 0.35f, 0.5f, 1});
            break;
        case EventoJogo::Tipo::BatalhaFim:
            hud_.aviso(e.alvo == "vitoria" ? "A horda foi vencida!" : "A horda foi vencida, mas a praça foi saqueada.",
                       e.alvo == "vitoria" ? cor::ouro : cor::ruim);
            if (e.quantidade > 0) textoFlutuante(mundo_.jogador.pos - glm::vec2(0, 30), std::format("+{} Ouro", e.quantidade), cor::ouro);
            flash_ = std::max(flash_, 0.8f);
            som.tocar(ke::Som::Magia);
            ke::log::info("fim da batalha: {}", e.texto);
            salvar();
            break;
        case EventoJogo::Tipo::Transformou:
            nomeRegiao_ = e.texto;
            tituloRegiao_ = 3.5f;
            flash_ = 1.0f;
            cam_.tremor = std::max(cam_.tremor, 2.5f);
            hud_.aviso(e.texto + "!", cor::ouro);
            ke::log::info("região transformada: {} -> {}", e.alvo, e.texto);
            salvar();  // um acontecimento desses não pode se perder
            break;
        }
    }
}

void WorldScene::efeitosAmbiente(float dt) {
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    // Cinzas caindo na era sombria; no inverno, neve
    const bool inverno = mundo_.relogio.estacao() == Estacao::Inverno || mundo_.infoAtual().neve;  // 1.40: no Vale do Lobo, sempre
    const float taxa = inverno ? 30.0f : 12.0f * std::max(0.0f, 1.0f - mundo_.reino.eraVisual);
    tempoCinzas_ += dt * taxa;
    while (tempoCinzas_ >= 1.0f) {
        tempoCinzas_ -= 1.0f;
        ke::Particula p;
        p.pos = cam_.canto() + glm::vec2(u(rng_) * 700.0f - 30.0f, -4.0f);
        p.vel = {6.0f + u(rng_) * 10.0f, 10.0f + u(rng_) * 12.0f};
        const float g = inverno ? 0.9f + u(rng_) * 0.1f : 0.55f + u(rng_) * 0.25f;
        p.cor = {g, g, g * 1.02f, inverno ? 0.85f : 0.55f};
        p.vida = p.vidaMax = 14.0f;
        p.tamanho = u(rng_) > 0.8f ? 2.0f : 1.0f;
        part_.emitir(p);
    }
    // Fase 10: folhas de outono caindo (no vilarejo e na floresta)
    if (mundo_.relogio.estacao() == Estacao::Outono && mundo_.regiaoAtual != "cripta") {
        tempoFolhas_ += dt * 9.0f;
        while (tempoFolhas_ >= 1.0f) {
            tempoFolhas_ -= 1.0f;
            ke::Particula p;
            p.pos = cam_.canto() + glm::vec2(u(rng_) * 700.0f - 30.0f, -4.0f);
            p.vel = {12.0f + u(rng_) * 14.0f, 14.0f + u(rng_) * 10.0f};
            static const glm::vec4 folhas[] = {{0.85f, 0.45f, 0.15f, 0.9f}, {0.75f, 0.3f, 0.12f, 0.9f}, {0.9f, 0.7f, 0.25f, 0.9f}};
            p.cor = folhas[static_cast<int>(u(rng_) * 2.99f)];
            p.vida = p.vidaMax = 12.0f;
            p.tamanho = 2.0f;
            part_.emitir(p);
        }
    }
    const float escuro = mundo_.escuridao();
    // Chuva de meteoros: riscos de luz atravessando o céu
    if (mundo_.eventoAgora("meteoros") && escuro > 0.4f && mundo_.regiaoAtual != "cripta") {
        tempoMeteoro_ -= dt;
        if (tempoMeteoro_ <= 0.0f) {
            tempoMeteoro_ = 0.12f + u(rng_) * 0.45f;
            const glm::vec2 inicio = cam_.canto() + glm::vec2(u(rng_) * 640.0f - 60.0f, u(rng_) * 140.0f);
            const glm::vec2 dir = glm::normalize(glm::vec2(1.0f, 0.55f + u(rng_) * 0.3f));
            for (int i = 0; i < 14; ++i) {
                ke::Particula p;
                p.pos = inicio - dir * (i * 3.0f);
                p.vel = dir * 240.0f;
                p.cor = {0.75f + 0.25f * (i == 0), 0.85f, 1.0f, 1.0f - i * 0.065f};
                p.tamanho = i < 6 ? 2.0f : 1.0f;
                p.vida = p.vidaMax = 0.9f;
                p.aditiva = true;
                ceu_.emitir(p);
            }
        }
    }
    // Festival na era renascida em diante: fogos sobre a praça
    if (mundo_.festivalAgora() && mundo_.noVilarejo() && mundo_.reino.eraVisual >= 1.5f && escuro > 0.3f) {
        tempoFogos_ -= dt;
        if (tempoFogos_ <= 0.0f) {
            tempoFogos_ = 0.5f + u(rng_) * 0.9f;
            // No alto da tela, sobre a praça (sem sair do que se vê)
            const glm::vec2 centro{33.0f * 16 + (u(rng_) - 0.5f) * 260.0f, cam_.canto().y + 55.0f + u(rng_) * 80.0f};
            static const glm::vec4 cores[] = {{1.0f, 0.4f, 0.4f, 1}, {0.5f, 0.8f, 1.0f, 1}, {1.0f, 0.9f, 0.4f, 1}, {0.7f, 1.0f, 0.6f, 1}, {0.9f, 0.6f, 1.0f, 1}};
            const glm::vec4 c = cores[static_cast<int>(u(rng_) * 4.99f)];
            for (int i = 0; i < 40; ++i) {
                const float ang = i / 40.0f * 6.2832f;
                ke::Particula p;
                p.pos = centro;
                p.vel = glm::vec2(std::cos(ang), std::sin(ang)) * (55.0f + u(rng_) * 35.0f);
                p.cor = c;
                p.vida = p.vidaMax = 1.1f + u(rng_) * 0.4f;
                p.gravidade = 30.0f;
                p.atrito = 1.2f;
                p.tamanho = 2.0f;
                p.aditiva = true;
                ceu_.emitir(p);
            }
            cam_.tremor = std::max(cam_.tremor, 0.6f);
        }
    }
    // Fumaça das chaminés das casas reconstruídas
    tempoFumaca_ += dt;
    if (tempoFumaca_ > 0.22f) {
        tempoFumaca_ = 0.0f;
        for (const auto& b : mundo_.reino.construcoes) {
            glm::vec2 c;
            if (!rend_.chamine(mundo_, b, c)) continue;
            ke::Particula p;
            p.pos = c + glm::vec2(u(rng_) * 4.0f, 0.0f);
            p.vel = {4.0f + u(rng_) * 4.0f, -12.0f - u(rng_) * 6.0f};
            const float g = 0.45f + u(rng_) * 0.15f;
            p.cor = {g, g, g, 0.45f};
            p.vida = p.vidaMax = 2.5f;
            p.tamanho = 2.0f;
            part_.emitir(p);
        }
    }
    // Vida de cada era (no vilarejo; fora dele só na terra purificada)
    const float era = mundo_.noVilarejo() ? mundo_.reino.eraVisual : static_cast<float>(mundo_.eraEm(mundo_.jogador.pos));
    const bool noite = mundo_.relogio.escuridao() > 0.5f;
    tempoAtmosfera_ += dt;
    if (era >= 0.6f && tempoAtmosfera_ > 0.12f) {
        tempoAtmosfera_ = 0.0f;
        const glm::vec2 c = cam_.canto();
        ke::Particula p;
        p.pos = c + glm::vec2(u(rng_) * 640.0f, u(rng_) * 360.0f);
        if (noite) {  // vagalumes
            p.vel = {u(rng_) * 16.0f - 8.0f, u(rng_) * 10.0f - 6.0f};
            p.cor = {0.8f, 1.0f, 0.4f, 0.9f};
            p.vida = p.vidaMax = 2.0f + u(rng_) * 2.0f;
            p.aditiva = true;
            part_.emitir(p);
        } else if (era >= 1.6f) {  // pétalas e borboletas
            const bool petala = u(rng_) < 0.6f;
            p.pos.y = c.y - 4.0f;
            p.vel = petala ? glm::vec2(10.0f + u(rng_) * 10.0f, 14.0f + u(rng_) * 8.0f) : glm::vec2(u(rng_) * 30.0f - 15.0f, u(rng_) * 10.0f);
            static const glm::vec4 cores[] = {{0.95f, 0.7f, 0.8f, 0.9f}, {1.0f, 0.95f, 0.6f, 1}, {0.6f, 0.8f, 1.0f, 1}};
            p.cor = cores[petala ? 0 : 1 + static_cast<int>(u(rng_) * 2)];
            if (!petala) p.pos.y = c.y + u(rng_) * 360.0f;
            p.vida = p.vidaMax = 10.0f;
            p.tamanho = petala ? 1.0f : 2.0f;
            part_.emitir(p);
        }
        if (era >= 2.6f) {  // poeira mágica subindo
            ke::Particula m;
            m.pos = c + glm::vec2(u(rng_) * 640.0f, 360.0f * (0.3f + 0.7f * u(rng_)));
            m.vel = {u(rng_) * 6.0f - 3.0f, -10.0f - u(rng_) * 10.0f};
            m.cor = u(rng_) < 0.5f ? glm::vec4(0.6f, 0.85f, 1.0f, 0.8f) : glm::vec4(1.0f, 0.85f, 0.45f, 0.8f);
            m.vida = m.vidaMax = 3.0f;
            m.aditiva = true;
            part_.emitir(m);
        }
    }
    // O dragão da Alta Fantasia cruza o céu de vez em quando
    if (!mundo_.aCeuAberto()) dragaoAtivo_ = false;  // 1.29.1: nas minas, na cripta e na Torre não há céu
    else if (era >= 2.9f) {
        if (!dragaoAtivo_) {
            proximoDragao_ -= dt;
            if (proximoDragao_ <= 0.0f) {
                dragaoAtivo_ = true;
                dragaoX_ = cam_.canto().x - 100.0f;
                dragaoY_ = cam_.canto().y + 80.0f + u(rng_) * 120.0f;
            }
        } else {
            dragaoX_ += 95.0f * dt;
            dragaoY_ -= 8.0f * dt;
            if (dragaoX_ > cam_.canto().x + 760.0f) dragaoAtivo_ = false, proximoDragao_ = 35.0f + u(rng_) * 30.0f;
        }
    }
    // Faíscas das tochas e da fogueira
    for (auto [e, pos, l] : mundo_.reg.view<const Posicao, const Luz>().each()) {
        if (u(rng_) > (l.raio > 60.0f ? 0.15f : 0.04f)) continue;
        ke::Particula p;
        p.pos = pos.v + l.desloc + glm::vec2(u(rng_) * 4.0f - 2.0f, -2.0f);
        p.vel = {u(rng_) * 8.0f - 4.0f, -20.0f - u(rng_) * 15.0f};
        p.cor = {1.0f, 0.6f, 0.25f, 0.9f};
        p.vida = p.vidaMax = 0.6f + u(rng_) * 0.5f;
        p.aditiva = true;
        part_.emitir(p);
    }
}

void WorldScene::atualizar(double dtD) {
    const float dt = static_cast<float>(dtD);
    tempo_ += dt;
    verificarGravacao(false);  // fase 17: o salvamento terminou?
    if (ctx_.roteiro) ctx_.roteiro->noMundo(*this);
    hud_.definirEscalaTexto(ctx_.opcoes.textoGrande ? 2 : 1);  // fase 20
    {
        const ke::Input& in = ctx_.app.input();
        hud_.definirTeclas(nomeTecla(in, "livro"), nomeTecla(in, "obras"), nomeTecla(in, "mensagens"), nomeTecla(in, "conselho"));
    }

    // 1.37: a coroa contestada se abre sozinha, uma vez por dia, até ter resposta
    if (mundo_.pretendente() && disputaVista_ != mundo_.relogio.dia && pilha_.empty() && transicao_ < 0.0f && tituloEra_ <= 0.0f && tituloNovo_ <= 0.0f &&
        cartao_.tempo <= 0.0f && colocando_.empty() && !mundo_.emBatalha() && mundo_.noVilarejo()) {
        disputaVista_ = mundo_.relogio.dia;
        selDisputa_ = 0;
        abrir(Painel::Disputa);
    }
    // 1.38: o terceiro chamado: o livro da família se abre sozinho, uma vez
    if (mundo_.dinastiaCompleta() && !mundo_.marcos.contains("livro_da_familia") && pilha_.empty() && transicao_ < 0.0f && tituloEra_ <= 0.0f && tituloNovo_ <= 0.0f &&
        cartao_.tempo <= 0.0f && colocando_.empty() && !mundo_.emBatalha() && mundo_.noVilarejo() && (!ctx_.roteiro || ctx_.roteiro->noLivro())) {
        mundo_.marcar("livro_da_familia", "", true);
        abrirDinastia();
    }
    // 1.36: um reinado sem chamado: a escolha se abre uma vez, quando nada mais está na tela
    if (mundo_.coroaEterna() && mundo_.chamado.oferecido < mundo_.linhagem.reinado && pilha_.empty() && transicao_ < 0.0f && tituloEra_ <= 0.0f &&
        tituloNovo_ <= 0.0f && cartao_.tempo <= 0.0f && colocando_.empty() && !mundo_.emBatalha() && mundo_.noVilarejo() && (!ctx_.roteiro || ctx_.roteiro->noChamado())) {
        mundo_.chamado.oferecido = mundo_.linhagem.reinado;
        if (!mundo_.chamadosOferecidos().empty()) abrirChamado();
    }
    mundo_.relogio.parado = !pilha_.empty() || transicao_ >= 0.0f;  // fase 17: qualquer painel aberto (a pilha diz tudo)


                            aberto(Painel::Escolha) || aberto(Painel::Conselho) || aberto(Painel::Decisao) || aberto(Painel::Guilda) || aberto(Painel::Cozinha) || aberto(Painel::Alas) || aberto(Painel::Brasao);
    feridoFlash_ = std::max(0.0f, feridoFlash_ - dt);
    // Fase 18: raios na tempestade (um clarão e o trovão de vez em quando)
    if (mundo_.tempoAqui().raios && pilha_.empty()) {
        proximoRaio_ -= dt;
        if (proximoRaio_ <= 0.0f) {
            std::uniform_real_distribution<float> u(6.0f, 16.0f);
            proximoRaio_ = u(rng_);
            flash_ = std::max(flash_, 0.55f);
            cam_.tremor = std::max(cam_.tremor, 1.0f);
            ctx_.app.audio().tocar(ke::Som::Construir);
        }
    }
    tituloRegiao_ = std::max(0.0f, tituloRegiao_ - dt);
    tituloEra_ = std::max(0.0f, tituloEra_ - dt);
    if (pilha_.empty()) cartao_.tempo = std::max(0.0f, cartao_.tempo - dt);  // espera o painel fechar
    bool chefeCaindo = false;  // 1.33: e também espera o chefe derrotado terminar de cair, para não cobrir a cena
    for (auto [e, c] : mundo_.reg.view<const Caindo>().each()) chefeCaindo |= c.duracao > 2.0f;
    if (tituloEra_ <= 0.0f && !chefeCaindo) tituloNovo_ = std::max(0.0f, tituloNovo_ - dt);  // o título espera a era terminar de ser anunciada
    // Música: a era do reino no vilarejo; trilha de perigo na floresta e na cripta
    ctx_.app.audio().definir(mundo_.noVilarejo() ? (mundo_.coroaEterna() ? 4.0f : mundo_.reino.eraVisual) : static_cast<float>(mundo_.eraEm(mundo_.jogador.pos)),
                             mundo_.relogio.escuridao(), mundo_.regiaoHostil() || mundo_.emBatalha() ? 1.0f : 0.0f);
    // Fase 20: os sons de fundo de cada região (a floresta purificada canta)
    const std::string& reg = mundo_.regiaoAtual;
    ctx_.app.audio().definirAmbiente(reg == "cripta"   ? ke::Ambiente::Cripta
                                     : reg == "minas"  ? ke::Ambiente::Minas
                                     : reg == "floresta" ? (mundo_.transformacao("floresta") ? ke::Ambiente::FlorestaEncantada : ke::Ambiente::Floresta)
                                     : reg == "terra_elfos" ? ke::Ambiente::FlorestaEncantada
                                     : reg == "terra_culto" ? ke::Ambiente::Cripta
                                                         : ke::Ambiente::Vilarejo);

    if (transicao_ >= 0.0f) {
        const float antes = transicao_;
        transicao_ += dt * 1.25f;
        if (antes < 1.0f && transicao_ >= 1.0f) {  // tela preta: troca o dia
            if (derrota_) mundo_.reviver();
            else mundo_.dormir(desmaio_);
        }
        if (transicao_ >= 2.0f) transicao_ = -1.0f;
        mundo_.passo(dt, {});
    } else if (aberto(Painel::Pausa)) entradaPausa();
    else if (entradaLivro()) {
        mundo_.passo(dt, {});
    } else if (aberto(Painel::Leitura)) {
        // Lendo um fragmento: E ou Esc fecha (e volta para as Crônicas, se veio de lá)
        ke::Input& in = ctx_.app.input();
        if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_ESCAPE) ||
            in.pressionou(SDL_SCANCODE_SPACE) || in.clicou(ke::BotaoMouse::Esquerdo))
            fechar(Painel::Leitura);
        mundo_.passo(dt, {});
    } else if (aberto(Painel::Relatorio)) {
        ke::Input& in = ctx_.app.input();
        if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_ESCAPE) ||
            in.pressionou(SDL_SCANCODE_SPACE) || in.clicou(ke::BotaoMouse::Esquerdo)) {
            fechar(Painel::Relatorio);
            // Caso que o conselho trouxe esta manhã: abre logo depois do relatório
            if (mundo_.decisaoAtual() && mundo_.ultimaDecisao == mundo_.relogio.dia) abrir(Painel::Decisao), selDecisao_ = 0;
        }
        mundo_.passo(dt, {});
    } else if (aberto(Painel::Conversa)) entradaDialogo(dt);
    else if (aberto(Painel::Escolha)) entradaEscolha();
    else if (aberto(Painel::Audiencia)) entradaAudiencia();
    else if (aberto(Painel::Chamado)) entradaChamado();
    else if (aberto(Painel::Irmao)) entradaIrmao();
    else if (aberto(Painel::Disputa)) entradaDisputa();
    else if (aberto(Painel::Heranca)) entradaHeranca();
    else if (aberto(Painel::Dinastia)) entradaDinastia();
    else if (aberto(Painel::Decisao)) entradaDecisao();
    else if (aberto(Painel::Conselho)) entradaConselho();
    else if (aberto(Painel::Guilda)) entradaGuilda();
    else if (aberto(Painel::Cozinha)) entradaCozinha();
    else if (aberto(Painel::Alas)) entradaAlas();
    else if (aberto(Painel::Brasao)) entradaBrasao();
    else if (aberto(Painel::Mensagens)) entradaMensagens();
    else if (aberto(Painel::Ficha)) entradaFicha();
    else if (aberto(Painel::Povo)) entradaPovo();
    else if (aberto(Painel::Vizinhos)) entradaVizinhos();
    else if (aberto(Painel::Regioes)) entradaRegioes(); else if (aberto(Painel::Mercado)) entradaMercado();
    else if (aberto(Painel::Familia)) entradaFamilia();
    else if (aberto(Painel::Guarda)) entradaGuarda();
    else if (aberto(Painel::Construcao)) entradaPainel();
    else if (aberto(Painel::Forja)) entradaForja();
    else if (aberto(Painel::Loja)) entradaLoja();
    else if (aberto(Painel::Cronicas)) entradaCronicas();
    else if (aberto(Painel::Diario)) {
        ke::Input& in = ctx_.app.input();
        if (in.pressionouAcao("diario") || in.pressionou(SDL_SCANCODE_ESCAPE) || in.pressionou(SDL_SCANCODE_E) || cliqueFecha(in, hud_.cliques))
            fechar(Painel::Diario);
    } else if (aberto(Painel::MenuObras)) entradaMenuObras();
    else if (aberto(Painel::Reino)) entradaPainelReino();
    else if (!colocando_.empty()) entradaColocacao();
    else entradaJogo();

    hud_.acertarRelogio(mundo_.relogio);  // as mensagens desta virada já levam o dia novo
    tratarEventos();
    efeitosAmbiente(dt);
    part_.atualizar(dt);
    ceu_.atualizar(dt);
    hud_.atualizar(dt);
    for (auto& f : flutuantes_) {
        f.vida -= dt;
        f.pos.y -= dt * 14.0f;
    }
    std::erase_if(flutuantes_, [](const Flutuante& f) { return f.vida <= 0.0f; });
    flash_ = std::max(0.0f, flash_ - dt * 1.5f);
    // Sempre o tamanho do mapa atual (acordar em casa depois de cair na cripta também troca de mapa)
    if (cam_.limite != mundo_.tamanhoPixels()) {
        cam_.limite = mundo_.tamanhoPixels();
        cam_.posicionar(mundo_.jogador.pos - glm::vec2(0, 10));
    }
    cam_.seguir(mundo_.jogador.pos - glm::vec2(0, 10), dt, 8.0f);
    cam_.atualizarTremor(dt);
}

void WorldScene::renderizar(float) {
    ke::Renderer2D& r = ctx_.app.renderer();
    const ke::BitmapFont& f = ctx_.app.fonte();

    // 1) Mapa de luz (só quando escurece)
    const bool noite = mundo_.escuridao() > 0.0f || mundo_.relogio.minutos < 7 * 60;
    if (noite) {
        luz_.comecar(mundo_.luzAmbiente());
        r.comecar(cam_.projecao());
        rend_.desenharLuzes(r, mundo_, cam_, tempo_);
        r.terminar();
        luz_.terminar();
    }

    // 2) Mundo
    r.comecar(cam_.projecao());
    rend_.desenhar(r, mundo_, cam_, tempo_, part_, mostrarColisoes_);
    if (noite) {
        // A cena é multiplicada pela luz (a textura do framebuffer vem de cabeça para baixo)
        r.definirMistura(ke::Mistura::Multiplicar);
        r.quad(luz_.textura(), cam_.canto(), cam_.vista, {0, 1, 1, 0});
        r.definirMistura(ke::Mistura::Normal);
    }
    // Fogos e estrelas cadentes: por cima da escuridão
    r.definirMistura(ke::Mistura::Aditiva);
    for (const auto& p : ceu_.particulas()) {
        glm::vec4 c = p.cor;
        c.a *= std::clamp(p.vida / p.vidaMax * 1.5f, 0.0f, 1.0f);
        r.retangulo(glm::floor(p.pos), glm::vec2(p.tamanho), c);
    }
    r.definirMistura(ke::Mistura::Normal);
    if (pilha_.empty() && transicao_ < 0.0f && colocando_.empty())


        rend_.desenharAlvo(r, f, mundo_, tempo_);
        hud_.baloes(r, mundo_, cam_.canto(), cam_.vista);  // 1.40
    std::string motivoObra;
    bool obraValida = false;
    if (!colocando_.empty()) {
        // Prévia da obra: verde onde dá para construir, vermelho onde não dá
        const BuildingDef& d = ctx_.dados.construcoes.at(colocando_);
        const glm::ivec2 t = tileFantasma();
        obraValida = mundo_.podeConstruir(colocando_, t, &motivoObra);
        const glm::vec4 c = obraValida ? glm::vec4(0.3f, 0.9f, 0.4f, 1) : glm::vec4(0.95f, 0.3f, 0.25f, 1);
        const float pulso = 0.25f + 0.08f * std::sin(tempo_ * 6.0f);
        r.retangulo(glm::vec2(t * 16), glm::vec2(d.tamanho * 16), {c.r, c.g, c.b, pulso});
        r.retangulo({t.x * 16.0f, (t.y + d.tamanho.y) * 16.0f}, {d.tamanho.x * 16.0f, 16.0f}, {c.r, c.g, c.b, pulso * 0.4f});
        r.contorno(glm::vec2(t * 16), glm::vec2(d.tamanho * 16), c);
        // Fase 20: ✓ ou ✗ no canto (a cor nunca é a única pista)
        r.retangulo(glm::vec2(t * 16) + glm::vec2(1, 1), {10, 10}, {0.05f, 0.04f, 0.04f, 0.85f});
        hud_.marcaSimNao(r, glm::vec2(t * 16) + glm::vec2(3, 2), obraValida);
        const ke::SpriteRegion& s = ctx_.app.recursos().regiao(std::format("{}_n1", d.aparencia));
        r.sprite(s, {t.x * 16.0f + d.tamanho.x * 8.0f - s.tamanho.x / 2.0f, (t.y + d.tamanho.y) * 16.0f - s.tamanho.y}, {1, 1, 1, 0.55f});
    }
    for (const auto& t : flutuantes_) {
        glm::vec4 c = t.cor;
        c.a = std::min(1.0f, t.vida * 1.5f);
        f.desenharCentralizado(r, t.texto, t.pos, c);
    }
    if (dragaoAtivo_) {
        // Sombra no chão bem abaixo e o dragão no alto, batendo as asas
        r.sprite(ctx_.app.recursos().regiao("sombra"), {dragaoX_ - 10.0f, dragaoY_ + 110.0f}, {1, 1, 1, 0.6f}, false, 3.0f);
        const ke::SpriteRegion& d = ctx_.app.recursos().regiao(std::format("dragao_{}", static_cast<int>(tempo_ * 4.0f) % 2));
        r.sprite(d, glm::floor(glm::vec2(dragaoX_, dragaoY_)));
    }
    r.terminar();

    // 3) Interface em coordenadas da tela (os painéis registram de novo onde o mouse pode clicar)
    hud_.cliques.limpar();
    r.comecar(glm::ortho(0.0f, 640.0f, 360.0f, 0.0f, -1.0f, 1.0f));
    // Aurora mágica: faixas de luz ondulando no alto do céu (fora da cripta)
    if (const float escuro = mundo_.escuridao(); mundo_.eventoAgora("aurora") && escuro > 0.3f && mundo_.regiaoAtual != "cripta") {
        r.definirMistura(ke::Mistura::Aditiva);
        static const glm::vec3 cores[3] = {{0.25f, 0.95f, 0.6f}, {0.3f, 0.7f, 1.0f}, {0.7f, 0.45f, 1.0f}};
        for (int k = 0; k < 3; ++k)
            for (int x = 0; x < 640; x += 4) {
                const float y = 30.0f + k * 26.0f + std::sin(x * 0.018f + tempo_ * 0.5f + k * 1.7f) * 16.0f;
                const float a = (0.14f + 0.08f * std::sin(x * 0.05f + tempo_ * 1.3f + k)) * escuro;
                r.retangulo({static_cast<float>(x), y}, {4, 26.0f + 10.0f * std::sin(x * 0.03f + k)}, {cores[k], a});
            }
        r.definirMistura(ke::Mistura::Normal);
    }
    if (flash_ > 0.0f) r.retangulo({0, 0}, {640, 360}, {1.0f, 0.95f, 0.85f, flash_ * 0.6f});
    if (feridoFlash_ > 0.0f) r.retangulo({0, 0}, {640, 360}, {0.7f, 0.05f, 0.05f, feridoFlash_ * 0.45f});
    desenharClima(r);  // fase 18: por cima do mundo, por baixo da interface
    // 1.30: a cor da era fica no mundo; a interface sai com as cores dela, legível em qualquer era
    r.terminar();
    ctx_.app.tela().aplicarCor(grade(), tempo_);
    r.comecar(glm::ortho(0.0f, 640.0f, 360.0f, 0.0f, -1.0f, 1.0f));
    hud_.definirPainel(!pilha_.empty());
    hud_.desenhar(r, mundo_, tempo_);
    hud_.combate(r, mundo_, tempo_);
    if (tituloEra_ > 0.0f) {
        const float a = std::min(1.0f, std::min(tituloEra_, 5.0f - tituloEra_) * 1.5f);
        // 1.31: a vista do reino na era que começa, em cima do nome dela
        const float d = hud_.cena(r, std::format("era_{}", eraAnunciada_), {200, 34}, {240, 135}, a) ? 48.0f : 0.0f;
        r.retangulo({0, 130 + d}, {640, 60}, {0.02f, 0.02f, 0.03f, 0.55f * a});
        f.desenharCentralizado(r, "Uma nova era começa", {320, 145 + d}, {cor::texto.r, cor::texto.g, cor::texto.b, a}, true, 2);
        f.desenharCentralizado(r, nomeEra_, {320, 168 + d}, {cor::ouro.r, cor::ouro.g, cor::ouro.b, a}, true, 4);
    }
    if (cartao_.tempo > 0.0f && pilha_.empty() && tituloEra_ <= 0.0f) {
        const float a = std::min(1.0f, std::min(cartao_.tempo, 6.0f - cartao_.tempo) * 2.0f);
        const float alt = cartao_.legenda.empty() ? 18.0f : 29.0f;
        const glm::vec2 p{386, 190};
        if (hud_.cena(r, cartao_.cena, p, {240, 135}, a)) {
            r.retangulo({p.x, p.y + 135 - alt}, {240, alt}, {0.03f, 0.02f, 0.02f, 0.72f * a});
            f.desenharCentralizado(r, cartao_.titulo, {p.x + 120, p.y + 144 - alt}, cor::ouro * glm::vec4(1, 1, 1, a), true, 2);
            if (!cartao_.legenda.empty()) f.desenharCentralizado(r, cartao_.legenda, {p.x + 120, p.y + 127}, cor::texto * glm::vec4(1, 1, 1, a));
        }
    }
    if (tituloRegiao_ > 0.0f) {
        const float a = std::min(1.0f, tituloRegiao_);
        f.desenharCentralizado(r, nomeRegiao_, {320, 110}, {cor::ouro.r, cor::ouro.g, cor::ouro.b, a}, true, 4);
    }
    if (tituloNovo_ > 0.0f && tituloEra_ <= 0.0f) {
        const float a = std::min(1.0f, std::min(tituloNovo_, 4.5f - tituloNovo_) * 1.5f);
        r.retangulo({0, 130}, {640, 60}, {0.02f, 0.02f, 0.03f, 0.55f * a});
        f.desenharCentralizado(r, mundo_.herdeira() ? "O povo agora a chama de" : "O povo agora o chama de", {320, 145}, {cor::texto.r, cor::texto.g, cor::texto.b, a}, true, 2);
        f.desenharCentralizado(r, nomeTitulo_, {320, 168}, {cor::ouro.r, cor::ouro.g, cor::ouro.b, a}, true, 4);
    }
    if (aberto(Painel::Forja)) hud_.lojaForja(r, mundo_, opcoesForja(), selForja_);
    if (aberto(Painel::Loja)) hud_.lojaMercador(r, mundo_, ctx_.dados.npcs.at(loja_), selLoja_);
    if (aberto(Painel::Guarda)) hud_.painelGuarda(r, mundo_, selGuarda_, confirmarDispensa_, tempo_);
    if (aberto(Painel::Familia)) hud_.painelFamilia(r, mundo_, selFamilia_, confirmarSucessao_, tempo_);
    if (aberto(Painel::Mercado)) hud_.painelMercado(r, mundo_, mercadoCorvin_, abaMercado_, selMercado_, rolagemMercado_, tempo_);
    if (aberto(Painel::Diario)) hud_.diario(r, mundo_);
    if (aberto(Painel::Cronicas)) hud_.cronicas(r, mundo_, abaCronicas_, rolagem_, selFragmento_);
    if (aberto(Painel::Leitura))
        if (const PistaDef* p = ctx_.dados.lore.pista(leitura_)) hud_.leitura(r, *p);
        else if (const FinalCoroa* c = mundo_.coroaAtual(); c && leitura_ == "epilogo") {  // 1.18: o epílogo da Quinta Era
            PistaDef ep;
            ep.id = "coroa_" + mundo_.finalDaQueda();  // 1.31: a tela do final
            ep.titulo = c->nome;
            ep.texto = c->epilogo;
            hud_.leitura(r, ep);
        } else if (leitura_ == "dinastia") {  // 1.38: a abertura da nova dinastia
            PistaDef ab;
            ab.id = "era_0";
            ab.titulo = std::format("A {}ª dinastia", mundo_.dinastia.numero);
            ab.texto = mundo_.textoDaVolta();
            hud_.leitura(r, ab);
        }
    if (aberto(Painel::Construcao)) hud_.painelConstrucao(r, mundo_, painel_, opcoesPainel(), selPainel_, tempo_);
    if (conversa_) hud_.caixaDialogo(r, *conversa_, linhaFala_, static_cast<int>(letras_), tempo_);
    if (aberto(Painel::MenuObras)) hud_.menuObras(r, mundo_, opcoesObras(), selObra_);
    if (!colocando_.empty()) hud_.dicaColocacao(r, ctx_.dados.construcoes.at(colocando_).nivel(1)->nome, obraValida, motivoObra);
    if (aberto(Painel::Reino)) hud_.painelReino(r, mundo_);
    if (aberto(Painel::Regioes)) hud_.painelRegioes(r, mundo_, lugarTerras_, selRegioes_, tempo_);
    if (aberto(Painel::Conselho)) hud_.painelConselho(r, mundo_, selConselho_, propostoConselho(), tempo_);
    if (aberto(Painel::Guilda)) hud_.painelGuilda(r, mundo_, abaGuilda_, selGuilda_, passoExpedicao_, destinoSel_, grupoSel_, tempo_);
    if (aberto(Painel::Cozinha)) hud_.painelCozinha(r, mundo_, selCozinha_, tempo_);
    if (aberto(Painel::Alas)) hud_.painelAlas(r, mundo_, selAla_, tempo_);
    if (aberto(Painel::Brasao)) hud_.editorBrasao(r, mundo_, rascunho_, selBrasao_, tempo_);
    if (aberto(Painel::Mensagens)) hud_.painelMensagens(r, rolagemMensagens_);
    if (aberto(Painel::Povo)) hud_.painelPovo(r, mundo_, selPovo_, rolagemPovo_);
    if (aberto(Painel::Vizinhos)) hud_.painelVizinhos(r, mundo_, povoVizinhos_, selVizinhos_, tempo_);
    if (aberto(Painel::Ficha)) hud_.fichaHabitante(r, mundo_, fichaId_);
    if (aberto(Painel::Decisao) && mundo_.decisaoAtual()) {
        hud_.cliques.limpar();  // por cima do conselho: só as opções do caso valem para o mouse
        hud_.painelDecisao(r, mundo_, *mundo_.decisaoAtual(), selDecisao_, tempo_);
    }
    if (aberto(Painel::Escolha)) hud_.painelEscolha(r, mundo_, ctx_.dados.escolhas.at(escolha_), selEscolha_, tempo_);
    if (aberto(Painel::Audiencia)) hud_.painelAudiencia(r, mundo_, audiencia_, respostaAudiencia_, selAudiencia_, tempo_);
    if (aberto(Painel::Chamado)) hud_.painelChamado(r, mundo_, selChamado_, tempo_);
    if (aberto(Painel::Irmao)) hud_.painelIrmao(r, mundo_, irmao_, selIrmao_, tempo_);
    if (aberto(Painel::Disputa)) hud_.painelDisputa(r, mundo_, selDisputa_, tempo_);
    if (aberto(Painel::Heranca)) hud_.painelHeranca(r, mundo_, passoHeranca_, selRei_, selHeranca_, selEspaco_, espacos_, confirmarEspaco_, tempo_);
    else if (aberto(Painel::Dinastia)) hud_.painelDinastia(r, mundo_, livro_, paginaLivro_, selLivro_, tempo_);
    if (aberto(Painel::Relatorio) && transicao_ < 0.0f && !aberto(Painel::Leitura)) hud_.relatorioManha(r, mundo_);
    if (const int aba = abaAberta(); aba >= 0) {
        std::vector<std::string> nomes, teclas;
        for (const AbaLivro& a : ABAS_LIVRO) nomes.push_back(a.nome), teclas.push_back(nomeTecla(ctx_.app.input(), a.acao));
        hud_.abasLivro(r, nomes, teclas, aba);
    }
    if (aberto(Painel::Pausa)) hud_.menuPausa(r, OPCOES_PAUSA, selPausa_);
    if (aberto(Painel::Pausa) && telaOpcoes_.aberta()) telaOpcoes_.desenhar(r, f, ctx_);
    if (!pilha_.empty()) hud_.desenharAvisos(r, conversa_ ? 232.0f : aberto(Painel::Regioes) ? 308.0f : 326.0f);  // 1.30: o aviso do que acabou de ser feito no painel, por cima
    if (!aberto(Painel::Pausa) && transicao_ < 0.0f) hud_.desenharDica(r, ctx_.app.input().mouse(), !pilha_.empty());  // fase 20: por cima de tudo
    if (transicao_ >= 0.0f) {
        const float a = transicao_ < 1.0f ? transicao_ : 2.0f - transicao_;
        r.retangulo({0, 0}, {640, 360}, {0, 0, 0, std::clamp(a * 1.2f, 0.0f, 1.0f)});
        if (transicao_ > 0.7f && transicao_ < 1.3f)
            f.desenharCentralizado(r, derrota_ ? "Você caiu em combate..." : desmaio_ ? "Tudo fica escuro..." : "Zzz...", {320, 180},
                                   cor::apagado);
    }
    r.terminar();
}

void WorldScene::interfaceDepuracao() {
    ImGui::SetNextWindowPos({10, 10}, ImGuiCond_FirstUseEver);
    ImGui::Begin("Kingdom Engine — depuração (F1)");
    ImGui::Text("FPS %.0f | chamadas de desenho %d", ctx_.app.fps(), ctx_.app.renderer().chamadasDesenho());
    const Jogador& j = mundo_.jogador;
    ImGui::Text("Herói: (%.1f, %.1f) tile (%d, %d)", j.pos.x, j.pos.y, static_cast<int>(j.pos.x) / 16, static_cast<int>(j.pos.y) / 16);
    ImGui::Text("Entidades: %d | partículas: %d", static_cast<int>(mundo_.reg.storage<entt::entity>().size()),
                static_cast<int>(part_.particulas().size()));
    ImGui::Checkbox("Mostrar colisões", &mostrarColisoes_);
    if (ImGui::CollapsingHeader("Tempo", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("%s  %s", mundo_.relogio.textoData().c_str(), mundo_.relogio.textoHora().c_str());
        ImGui::SliderFloat("Minutos", &mundo_.relogio.minutos, 360.0f, 26.0f * 60.0f - 1.0f, "%.0f");
        ImGui::InputInt("Dia", &mundo_.relogio.dia);
        mundo_.relogio.dia = std::max(1, mundo_.relogio.dia);
        if (ImGui::Button("Dormir agora")) iniciarSono(false);
    }
    if (ImGui::CollapsingHeader("Moradores")) {
        for (auto [e, m, p, a, rel] : mundo_.reg.view<const Morador, const Posicao, const Agenda, Relacionamento>().each()) {
            const NpcDef& d = ctx_.dados.npcs.at(m.id);
            const ItemRotina* it = a.itemAtual >= 0 ? &d.rotina[a.itemAtual] : nullptr;
            ImGui::Text("%s: %s em %s%s", d.nome.c_str(), it ? it->acao.c_str() : "-", it ? it->local.c_str() : "-",
                        a.dormindo ? " (dormindo)" : "");
            ImGui::SliderInt(("Amizade##" + m.id).c_str(), &rel.afinidade, 0, 1000);
        }
    }
    if (ImGui::CollapsingHeader("Inventário", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (const auto& [id, r] : ctx_.dados.recursos) {
            int q = mundo_.inventario.quantidade(id);
            if (ImGui::InputInt(r.nome.c_str(), &q, 1, 10)) mundo_.inventario.definir(id, q);
        }
    }
    if (ImGui::CollapsingHeader("Reino", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("Desenvolvimento %d | era-alvo: %s", mundo_.reino.desenvolvimento(), nomeEra(mundo_.reino.eraAlvo()));
        ImGui::SliderInt("Forçar era (-1 = auto)", &mundo_.reino.eraForcada, -1, 3);
        ImGui::SliderFloat("Era visual", &mundo_.reino.eraVisual, 0.0f, 3.0f);
        if (ImGui::Button("Chamar o dragão (era 3)")) chamarDragao();
        ImGui::SameLine();
        if (ImGui::Button(ctx_.app.audio().mudo() ? "Som: mudo (M)" : "Som: ligado (M)")) ctx_.app.audio().alternarMudo();
        for (auto& b : mundo_.reino.construcoes) {
            const BuildingDef* d = mundo_.def(b);
            if (d && ImGui::SliderInt(b.id.c_str(), &b.level, 1, d->nivelMax()))
                if (const auto* nv = d->nivel(b.level)) b.name = nv->nome;
        }
    }
    if (ImGui::CollapsingHeader("Regiões")) {
        for (auto& [id, e] : mundo_.estadoRegioes) {
            ImGui::Text("%s (última visita: dia %d)", mundo_.nomeRegiao(id).c_str(), e.ultimaVisita);
            ImGui::SliderFloat(("Corrupção##" + id).c_str(), &e.corrupcao, 0.0f, 100.0f, "%.0f");
            ImGui::SliderFloat(("Segurança##" + id).c_str(), &e.seguranca, 0.0f, 100.0f, "%.0f");
            ImGui::SliderFloat(("Prosperidade##" + id).c_str(), &e.prosperidade, 0.0f, 100.0f, "%.0f");
        }
    }
    if (ImGui::Button("Salvar (F5)")) salvar();
    ImGui::SameLine();
    if (ImGui::Button("Recarregar save")) {
        std::string erro, aviso;
        if (auto d = ctx_.saves->carregar(ctx_.slot, &erro, &aviso)) ctx_.app.cenas().trocar(std::make_unique<WorldScene>(ctx_, d));
    }
    ImGui::End();
}

// ---------- Fase 20: o Livro do Reino ----------

int WorldScene::abaAberta() const {
    if (pilha_.empty()) return -1;
    for (int k = 0; k < N_ABAS; ++k)
        if (pilha_.back() == ABAS_LIVRO[k].painel && !(ABAS_LIVRO[k].painel == Painel::Mercado && mercadoCorvin_)) return k;
    return -1;
}

void WorldScene::abrirAba(int k) {
    k = (k % N_ABAS + N_ABAS) % N_ABAS;
    for (const AbaLivro& a : ABAS_LIVRO)  // uma aba por vez: a anterior fecha
        if (aberto(a.painel)) fechar(a.painel);
    abaLivro_ = k;
    const Painel p = ABAS_LIVRO[k].painel;
    if (p == Painel::Mercado) {
        abrirMercado(false, 0);
        return;
    }
    abrir(p);
    switch (p) {
    case Painel::Vizinhos:
        selVizinhos_ = 0;
        if (!mundo_.povoConhecido(povoVizinhos_)) povoVizinhos_ = ctx_.dados.faccoes.faccoes.front().id;
        break;
    case Painel::Familia: selFamilia_ = confirmarSucessao_ = 0; break;
    case Painel::Regioes:  // 1.34: o mapa abre em quem está pedindo alguma coisa
        selRegioes_ = 0;
        lugarTerras_ = "valdren";
        if (!mundo_.mundoVivo.pedidos.empty() && !mundo_.mundoVivo.pedidos.front().aldeia.empty()) lugarTerras_ = "aldeia:" + mundo_.mundoVivo.pedidos.front().aldeia;
        break;
    case Painel::Povo: selPovo_ = rolagemPovo_ = 0; break;
    case Painel::Mensagens: rolagemMensagens_ = 0; break;
    case Painel::Cronicas: rolagem_ = std::max(0, static_cast<int>(mundo_.cronicas.size()) - Hud::paginasVisiveis()); break;
    case Painel::Conselho:
        selConselho_ = 0;
        proposta_ = -1;
        break;
    default: break;
    }
}

// Com uma aba do Livro por cima: Tab passa para a próxima (Shift+Tab volta) e o clique na faixa troca de aba
bool WorldScene::entradaLivro() {
    const int aba = abaAberta();
    if (aba < 0) return false;
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("livro")) {
        const bool volta = in.segurando(SDL_SCANCODE_LSHIFT) || in.segurando(SDL_SCANCODE_RSHIFT);
        abrirAba(aba + (volta ? -1 : 1));
        return true;
    }
    if (in.clicou(ke::BotaoMouse::Esquerdo))
        if (const int id = hud_.cliques.em(in.mouse()); id >= Hud::ID_ABA && id < Hud::ID_ABA + N_ABAS) {
            abrirAba(id - Hud::ID_ABA);
            return true;
        }
    return false;
}

// Fase 21: a família. E casa, troca o tutor (entre os conselheiros que ensinam) ou passa a coroa (com confirmação)
void WorldScene::entradaFamilia() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("familia") || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Familia);
        return;
    }
    const auto acoes = hud_.acoesFamilia(mundo_);
    const int n = static_cast<int>(acoes.size());
    if (n == 0) return;
    selFamilia_ = std::clamp(selFamilia_, 0, n - 1);
    const int antes = selFamilia_;
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selFamilia_ = (selFamilia_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selFamilia_ = (selFamilia_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selFamilia_, n);
    if (selFamilia_ != antes) confirmarSucessao_ = 0;  // mudou de linha: a confirmação se perde
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    const std::string& a = acoes[selFamilia_];
    const std::string id = a.substr(2);
    if (a.starts_with("c:")) {
        if (mundo_.casar(id)) selFamilia_ = 0;
    } else if (a.starts_with("t:")) {
        // O próximo cargo ocupado que ensina alguma coisa (e depois, nenhum)
        std::vector<std::string> opcoes{""};
        for (const auto& [cargo, traco] : ctx_.dados.linhagem.tutores)
            if (!mundo_.ocupante(cargo).empty()) opcoes.push_back(cargo);
        const Membro* f = mundo_.linhagem.membro(std::stoi(id));
        const auto it = std::ranges::find(opcoes, f ? f->tutor : "");
        const size_t k = it == opcoes.end() ? 0 : (static_cast<size_t>(it - opcoes.begin()) + 1) % opcoes.size();
        if (opcoes.size() == 1) hud_.aviso("Nomeie alguém para o Conselho Real (G) para ter um tutor.", cor::ruim);
        mundo_.definirTutor(std::stoi(id), opcoes[k]);
    } else if (a.starts_with("k:")) {  // 1.36
        fechar(Painel::Familia);
        abrirChamado();
    } else if (a.starts_with("h:")) {  // 1.38
        fechar(Painel::Familia);
        abrirDinastia();
    } else if (a.starts_with("i:")) {  // 1.37
        fechar(Painel::Familia);
        irmao_ = std::stoi(id);
        selIrmao_ = 0;
        abrir(Painel::Irmao);
    } else if (a.starts_with("d:")) {
        fechar(Painel::Familia);
        selDisputa_ = 0;
        abrir(Painel::Disputa);
    } else {
        const int filho = std::stoi(id);
        if (!mundo_.podeSuceder(filho).empty()) {
            mundo_.passarCoroa(filho);  // mostra o motivo
        } else if (confirmarSucessao_ != filho) {
            confirmarSucessao_ = filho;  // a sucessão não volta atrás: pede o segundo E
        } else {
            confirmarSucessao_ = 0;
            fechar(Painel::Familia);
            mundo_.passarCoroa(filho);
            salvar();
        }
    }
}

// 1.34: o mapa das Terras. A/D (ou clique) escolhe o lugar; W/S e E dão a ordem: atender um pedido ou mandar uma esquadra
void WorldScene::entradaRegioes() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("terras") || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Regioes);
        return;
    }
    const auto lugares = mundo_.lugaresDoMapa();
    const int nl = static_cast<int>(lugares.size());
    int l = std::max(0, static_cast<int>(std::ranges::find(lugares, lugarTerras_) - lugares.begin()));
    if (l >= nl) l = 0;
    const int antes = l;
    if (in.pressionou(SDL_SCANCODE_A) || in.pressionou(SDL_SCANCODE_LEFT)) l = (l + nl - 1) % nl;
    if (in.pressionou(SDL_SCANCODE_D) || in.pressionou(SDL_SCANCODE_RIGHT)) l = (l + 1) % nl;
    if (in.clicou(ke::BotaoMouse::Esquerdo))
        if (const int id = hud_.cliques.em(in.mouse()) - Hud::ID_LUGAR; id >= 0 && id < nl) l = id;
    lugarTerras_ = lugares[l];
    if (l != antes) {
        selRegioes_ = 0;
        return;  // as áreas de clique ainda são do lugar anterior
    }
    const auto ordens = mundo_.ordensEm(lugarTerras_);
    const int n = static_cast<int>(ordens.size());
    if (n == 0) {
        if (in.pressionou(SDL_SCANCODE_E)) fechar(Painel::Regioes);  // sem nada a fazer ali, E fecha como antes
        return;
    }
    selRegioes_ = std::clamp(selRegioes_, 0, n - 1);
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selRegioes_ = (selRegioes_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selRegioes_ = (selRegioes_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selRegioes_, n);
    if (in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)
        if (mundo_.cumprirOrdem(ordens[selRegioes_], lugarTerras_) && ordens[selRegioes_].acao == "visitar") fechar(Painel::Regioes);  // 1.40: já está lá
}

// 1.15: a Guarda Real. E troca o posto, treina, reforça, dispensa (com confirmação) ou forma uma esquadra
void WorldScene::entradaGuarda() {
    ke::Input& in = ctx_.app.input();
    if (in.pressionouAcao("guarda") || in.pressionou(SDL_SCANCODE_ESCAPE) || cliqueFecha(in, hud_.cliques)) {
        fechar(Painel::Guarda);
        return;
    }
    const auto acoes = hud_.acoesGuarda(mundo_);
    const int n = static_cast<int>(acoes.size());
    if (n == 0) return;
    selGuarda_ = std::clamp(selGuarda_, 0, n - 1);
    const int antes = selGuarda_;
    if (in.pressionou(SDL_SCANCODE_W) || in.pressionou(SDL_SCANCODE_UP)) selGuarda_ = (selGuarda_ + n - 1) % n;
    if (in.pressionou(SDL_SCANCODE_S) || in.pressionou(SDL_SCANCODE_DOWN)) selGuarda_ = (selGuarda_ + 1) % n;
    const bool clique = listaComMouse(in, hud_.cliques, selGuarda_, n);
    if (selGuarda_ != antes) confirmarDispensa_ = 0;
    if (!(in.pressionou(SDL_SCANCODE_E) || in.pressionou(SDL_SCANCODE_RETURN) || in.pressionou(SDL_SCANCODE_SPACE) || clique)) return;
    const std::string& a = acoes[selGuarda_];
    const std::string id = a.substr(2);
    if (a.starts_with("f:")) {
        mundo_.formarEsquadra(id);
        return;
    }
    const int esq = std::stoi(id);
    if (a.starts_with("p:")) mundo_.proximoPosto(esq);
    else if (a.starts_with("t:")) mundo_.treinarEsquadra(esq);
    else if (a.starts_with("r:")) mundo_.reforcarEsquadra(esq);
    else if (confirmarDispensa_ != esq) confirmarDispensa_ = esq;  // dispensar não volta atrás: pede o segundo E
    else {
        confirmarDispensa_ = 0;
        mundo_.dispensarEsquadra(esq);
        selGuarda_ = 0;
    }
}
}
