#include "Game/Demo/Roteiro.h"

#include <format>
#include <set>
#include <tuple>
#include <fstream>

#include <SDL3/SDL_stdinc.h>
#include <glm/geometric.hpp>

#include "Engine/Core/Logger.h"
#include "Game/App/Contexto.h"
#include "Game/Exploration/Components.h"
#include "Game/NPC/Npc.h"
#include "Game/Scenes/TitleScene.h"
#include "Game/Scenes/WorldScene.h"

namespace koa {

namespace {

// Primeiro lugar livre para a obra, em espiral a partir de um ponto
glm::ivec2 lugarLivre(const World& w, const std::string& def, glm::ivec2 perto) {
    for (int raio = 0; raio < 30; ++raio)
        for (int dy = -raio; dy <= raio; ++dy)
            for (int dx = -raio; dx <= raio; ++dx)
                if (std::max(std::abs(dx), std::abs(dy)) == raio && w.podeConstruir(def, perto + glm::ivec2(dx, dy))) return perto + glm::ivec2(dx, dy);
    return {-1, -1};
}

entt::entity inimigoMaisPerto(World& w, const std::string& tipo) {
    entt::entity melhor = entt::null;
    float d = 1e9f;
    for (auto [e, p, i] : w.reg.view<Posicao, Inimigo>().each())
        if (i.tipo == tipo && glm::distance(p.v, w.jogador.pos) < d) d = glm::distance(p.v, w.jogador.pos), melhor = e;
    return melhor;
}

int contarEsgotados(World& w) {
    int n = 0;
    for (auto [e, c] : w.reg.view<Coletavel>().each()) n += c.esgotado;
    return n;
}

// Fase 15: herdeiro de frente para a água, sem nada por perto (o E vira "Pescar")
bool beiraDaAgua(World& w) {
    for (int y = 1; y + 1 < w.mapa.altura(); ++y)
        for (int x = 1; x + 1 < w.mapa.largura(); ++x) {
            if (w.mapa.em(x, y).terreno != T_AGUA || w.mapa.em(x, y - 1).terreno != T_AGUA || w.mapa.em(x, y + 1).terreno == T_AGUA || w.mapa.em(x, y + 1).solido) continue;  // duas fileiras de água: a boia cai longe
            w.jogador.pos = {x * 16.0f + 8.0f, (y + 1) * 16.0f + 6.0f};
            w.jogador.dir = Direcao::Cima;
            w.passo(1.0f / 60.0f, {});
            if (w.alvo().tipo == TipoInteracao::Pescar) return true;
        }
    return false;
}

int peixes(const World& w) {
    return w.inventario.quantidade("peixe") + w.inventario.quantidade("truta") + w.inventario.quantidade("peixe_dourado");
}

// Diante do canteiro i (virado para cima)
void diante(World& w, glm::vec2 alvo) {
    w.jogador.pos = alvo + glm::vec2(0, 12);
    w.jogador.dir = Direcao::Cima;
}
}

void Roteiro::capturar(const std::string& nome) {
    aguardando_ = true;
    ctx_.app.pedirCaptura(pasta_ / (nome + ".bmp"), [this] { aguardando_ = false; });
    relatorio_.push_back("captura: " + nome);
}

void Roteiro::verificar(bool ok, const std::string& d) {
    relatorio_.push_back(std::format("[{}] {}", ok ? "OK" : "FALHOU", d));
    ke::log::info("roteiro: [{}] {}", ok ? "OK" : "FALHOU", d);
    if (!ok) ++falhas_;
}

void Roteiro::terminar() {
    if (terminou_) return;
    terminou_ = true;
    relatorio_.push_back(std::format("RESULTADO: {} falha(s)", falhas_));
    std::filesystem::create_directories(pasta_);
    std::ofstream f(pasta_ / "relatorio.txt");
    for (const auto& l : relatorio_) f << l << "\n";
    ctx_.codigoSaida = falhas_ == 0 ? 0 : 1;
    ctx_.app.parar();
}

bool Roteiro::posicionarJunto(World& w, entt::entity e) {
    const glm::vec2 p = w.reg.get<Posicao>(e).v;
    const std::pair<glm::vec2, Direcao> lados[] = {
        {{0, 12}, Direcao::Cima}, {{0, -12}, Direcao::Baixo}, {{-12, -1}, Direcao::Direita}, {{12, -1}, Direcao::Esquerda}};
    const auto obst = w.obstaculos();
    for (const auto& [d, dir] : lados) {
        Jogador teste = w.jogador;
        teste.pos = p + d;
        if (ke::colide(w.mapa, teste.caixa(), obst)) continue;
        w.jogador.pos = teste.pos;
        w.jogador.dir = dir;
        return true;
    }
    return false;
}

// Próximo objeto útil, mais perto do herói, para o recurso que ainda falta
entt::entity Roteiro::proximoAlvo(World& w) {
    const BuildingData* casa = w.reino.construcao("casa_herdeiro");
    const BuildingDef* def = casa ? w.def(*casa) : nullptr;
    if (!def) return entt::null;
    const Custo falta = w.inventario.faltando(def->nivel(2)->custo);
    entt::entity melhor = entt::null;
    float dist = 1e9f;
    const auto obst = w.obstaculos();
    auto acessivel = [&](glm::vec2 p) {
        for (const glm::vec2 d : {glm::vec2{0, 12}, {0, -12}, {-12, -1}, {12, -1}}) {
            Jogador t = w.jogador;
            t.pos = p + d;
            if (!ke::colide(w.mapa, t.caixa(), obst)) return true;
        }
        return false;
    };
    for (auto [e, p, c] : w.reg.view<Posicao, Coletavel>().each()) {
        if (c.esgotado || !falta.contains(c.recurso)) continue;
        const float d = glm::distance(p.v, w.jogador.pos);
        if (d < dist && acessivel(p.v)) dist = d, melhor = e;
    }
    for (auto [e, p, s] : w.reg.view<Posicao, Saqueavel>().each()) {
        if (s.aberto || !falta.contains(s.recurso)) continue;
        const float d = glm::distance(p.v, w.jogador.pos);
        if (d < dist && acessivel(p.v)) dist = d, melhor = e;
    }
    return melhor;
}

void Roteiro::naTitulo(TitleScene& t) {
    if (aguardando_ || terminou_) return;
    ++quadro_;
    if (quadro_ < 50) return;
    if (quadro_ == 50) {
        capturar(fase_ == 0 ? "01_titulo" : "09_titulo_continuar");
        return;
    }
    ke::Input& in = ctx_.app.input();
    if (fase_ == 0) {
        // Novo Jogo (1ª opção sem save) -> espaços -> o primeiro, vazio
        switch (quadro_) {
        case 51:
            verificar(!t.temSave(), "pasta de saves de teste começa vazia");
            in.simularToque(SDL_SCANCODE_RETURN);
            return;
        case 70: capturar("01b_novo_jogo_espacos"); return;
        case 72: in.simularToque(SDL_SCANCODE_RETURN); break;
        default: return;
        }
    } else {
        // Passa por Carregar, Opções e Controles e volta para Continuar
        // (menu: Continuar, Novo Jogo, Carregar, Opções, Controles, Sair)
        switch (quadro_) {
        case 51: verificar(t.temSave(), "título oferece Continuar depois de salvar"); [[fallthrough]];
        case 53:
        case 78:
        case 103: in.simularToque(SDL_SCANCODE_S); return;
        case 55:
        case 80:
        case 105: in.simularToque(SDL_SCANCODE_RETURN); return;
        case 75: capturar("09b_carregar_espacos"); return;
        case 100: capturar("09c_opcoes"); return;
        case 125: capturar("09d_controles"); return;
        case 76:
        case 101:
        case 126: in.simularToque(SDL_SCANCODE_ESCAPE); return;
        case 127:
        case 129:
        case 131: {  // 1.31: o fundo do título em cada era
            const int era = (quadro_ - 125) / 2;
            t.mostrarEra(era);
            capturar(std::format("09e_titulo_era_{}", era));
            return;
        }
        case 133: t.mostrarEra(0); return;
        case 128:
        case 130:
        case 132:
        case 134: in.simularToque(SDL_SCANCODE_W); return;
        case 136: in.simularToque(SDL_SCANCODE_RETURN); break;  // "Continuar"
        default: return;
        }
    }
    etapa_ = 0;
    quadro_ = 0;
}

void Roteiro::noMundo(WorldScene& cena) {
    if (aguardando_ || terminou_) return;
    World& w = cena.mundo();
    ke::Input& in = ctx_.app.input();
    ++quadro_;
    if (++quadrosTotais_ > 60 * 560) {  // mais de 9 minutos de jogo simulado: algo travou
        verificar(false, "roteiro terminou dentro do tempo limite");
        terminar();
        return;
    }
    if (so_ >= 0) {  // --etapa: do jogo novo direto para ela, e acaba quando ela passa a vez
        if (fase_ == 0) fase_ = 1, etapa_ = so_, quadro_ = 1;
        if (etapa_ != so_) return terminar();
    }

    if (fase_ == 1) {
        // Fase 12: um caso do conselho abre sozinho depois do relatório da manhã; antes da etapa dele, fica para depois
        if (cena.decisaoAberta() && (etapa_ < 38 || etapa_ >= 42)) {
            in.simularToque(SDL_SCANCODE_ESCAPE);
            return;
        }
        // Fase 13: as hordas esperam a etapa delas (senão uma batalha cairia no meio das capturas antigas)
        if (etapa_ < 40) {
            w.hordaDia = 0;
            w.proximaHorda = std::max(w.proximaHorda, w.relogio.dia + 100);
        }
        switch (etapa_) {
        case 0: {
            if (quadro_ < 40) return;
            verificar(w.inventario.todos() == inventarioSalvo_, "inventário igual ao salvo");
            verificar(w.reino.construcao("casa_herdeiro")->level == 2, "casa continua no nível 2 após carregar");
            verificar(contarEsgotados(w) == esgotadosSalvos_, std::format("{} árvores/rochas esgotadas restauradas", esgotadosSalvos_));
            verificar(w.relogio.dia == 2, std::format("dia restaurado do save (dia {})", w.relogio.dia));
            if (quadro_ == 40) {
                const auto& rel = w.reg.get<Relacionamento>(w.morador("bram"));
                verificar(rel.conheceu && rel.afinidade == 25, std::format("amizade com Bram restaurada ({} pontos)", rel.afinidade));
                capturar("10_carregado");
                // 1.22: da margem, o herdeiro desce andando pelo píer (as tábuas sobre o lago se andam)
                w.jogador.pos = {32.0f * 16, 33.0f * 16 + 6};
                in.simularSegurar(SDL_SCANCODE_S, true);
            }
            if (quadro_ == 80) {
                in.simularSegurar(SDL_SCANCODE_S, false);
                verificar(w.jogador.pos.y > 35.0f * 16, std::format("andou pelo píer até a água (y = {:.0f})", w.jogador.pos.y / 16));
                capturar("10b_pier");
                proxima();
            }
            return;
        }
        case 1: {  // troca de atividade: às 13:00 o Bram volta do poço para a forja, andando
            const entt::entity bram = w.morador("bram");
            if (quadro_ == 1) {
                w.relogio.minutos = 12 * 60;
                w.posicionarMoradores();
                w.jogador.pos = w.reg.get<Posicao>(bram).v + glm::vec2(30, 20);
                xInicial_ = w.reg.get<Posicao>(bram).v.x;
                yInicial_ = w.reg.get<Posicao>(bram).v.y;
                w.relogio.minutos = 13 * 60 - 0.5f;
            }
            if (quadro_ == 90) capturar("11_morador_andando");
            if (quadro_ == 100) {
                const glm::vec2 agora = w.reg.get<Posicao>(bram).v;
                verificar(glm::distance(agora, {xInicial_, yInicial_}) > 24.0f,
                          std::format("Bram anda sozinho na troca de rotina ({:.0f} px)", glm::distance(agora, {xInicial_, yInicial_})));
                verificar(w.reg.get<Movimento>(bram).andando || w.reg.get<Movimento>(bram).caminho.empty(), "Bram segue um caminho (A*)");
            }
            // 1.25: os lugares novos das rotinas: o Oswin pesca no píer às 15:00 e a Edda descansa no banco da praça às 17:00
            auto perto = [&](const char* id, const char* local) {
                return glm::distance(w.reg.get<Posicao>(w.morador(id)).v, glm::vec2(w.locais.at(local) * 16) + glm::vec2(8, 12)) < 28.0f;
            };
            if (quadro_ == 102) {
                w.relogio.minutos = 15 * 60 + 30;
                w.posicionarMoradores();
                w.jogador.pos = {31 * 16 + 8, 32 * 16 + 14};
                w.jogador.dir = Direcao::Baixo;
            }
            if (quadro_ == 140) {
                verificar(perto("oswin", "pier"), "às 15:30 o Oswin pesca no píer");
                capturar("11b_oswin_pier");
            }
            if (quadro_ == 142) {
                w.relogio.minutos = 17 * 60 + 20;
                w.posicionarMoradores();
                w.jogador.pos = {30 * 16 + 8, 26 * 16 + 14};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 180) {
                verificar(perto("edda", "banco_praca"), "às 17:20 a Edda descansa no banco da praça");
                capturar("11c_edda_banco");
                proxima();
            }
            return;
        }
        case 2:  // noite: tochas, fogueira e janelas acesas
            if (quadro_ == 1) {
                w.relogio.minutos = 21 * 60 + 30;
                w.posicionarMoradores();
                w.jogador.pos = {29 * 16 + 8, 25 * 16 + 14};  // olhando a fogueira de longe (sem a etiqueta na frente)
                w.jogador.dir = Direcao::Direita;
            }
            if (quadro_ == 40) {
                verificar(w.relogio.escuridao() > 0.9f, "21:30 já é noite fechada");
                capturar("12_noite_fogueira");
            }
            if (quadro_ == 45) {
                const BuildingData* casa = w.reino.construcao("casa_herdeiro");
                w.jogador.pos = w.pontoPorta(*casa) + glm::vec2(0, 30);
            }
            if (quadro_ == 80) {
                capturar("12b_noite_casa");
                // 1.24: o Bram voltou para casa (21:00) e ainda não dormiu (22:00): a janela dele está acesa
                w.jogador.pos = {36 * 16 + 8, 8 * 16 + 14};  // a casa do Bram fica abaixo dos textos da tela
                w.jogador.dir = Direcao::Baixo;
            }
            if (quadro_ == 120) {
                verificar(w.casaAcesa("bram"), "às 21:30 o Bram está em casa e a janela acende");
                capturar("12c_noite_janelas");
            }
            if (quadro_ == 122) {  // 1.24: de manhãzinha, a névoa na borda da floresta (depois da captura acima)
                w.relogio.minutos = 6 * 60 + 10;
                w.posicionarMoradores();
                w.jogador.pos = {12 * 16 + 8, 10 * 16 + 14};
            }
            if (quadro_ == 160) {
                capturar("12d_manha_nevoa");
                proxima();
            }
            return;
        case 3:  // ficar acordado até as 2:00: desmaio
            if (quadro_ == 1) w.relogio.minutos = Relogio::FIM_DIA - 0.3f;
            if (quadro_ == 200) {
                verificar(w.relogio.dia == 3 && w.relogio.minutos < 6 * 60 + 30, std::format("desmaio às 2:00 leva ao dia 3 (dia {})", w.relogio.dia));
                capturar("13_depois_do_desmaio");
                proxima();
            }
            return;
        case 4: {  // fase 5: menu de obras → posicionar um campo com as teclas de verdade
            if (quadro_ == 1) {
                // Recursos de teste (equivale a horas de coleta)
                for (const char* r : {"madeira", "pedra", "ouro"}) w.inventario.definir(r, 400);
                w.inventario.definir("comida", 120);
                w.relogio.minutos = 9 * 60;
            }
            if (quadro_ == 2 && cena.relatorioAberto()) in.simularToque(SDL_SCANCODE_E);  // relatório do desmaio
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_B);
            if (quadro_ == 20) {
                verificar(cena.menuObrasAberto(), "B abre o menu de obras");
                capturar("15_menu_obras");
            }
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_D);  // 2ª da grade: campo
            if (quadro_ == 26) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 30) {
                verificar(cena.colocando() == "campo", "E no menu começa a posicionar o campo");
                const glm::ivec2 t = lugarLivre(w, "campo", {30, 27});
                alvoObra_ = t;
                const glm::ivec2 tam = ctx_.dados.construcoes.at("campo").tamanho;
                w.jogador.pos = {(t.x + tam.x / 2) * 16 + 8.0f, (t.y + tam.y + 1) * 16 + 12.0f};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 45) {
                verificar(cena.tileFantasma() == alvoObra_ && w.podeConstruir("campo", alvoObra_), "a prévia fica verde num terreno livre");
                capturar("16_colocando_campo");
            }
            if (quadro_ == 50) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 70) {
                const BuildingData* b = w.reino.construcao("campo_1");
                verificar(b && !b->constructed && b->tile == alvoObra_, "o campo vira obra no lugar escolhido");
                verificar(w.inventario.quantidade("madeira") == 400 - 8, "a obra cobrou o custo");
                capturar("17_obra_campo");
                proxima();
            }
            return;
        }
        case 5:  // mais obras: taverna (felicidade) e moradia (população)
            if (quadro_ == 1) {
                const std::string t = w.construir("taverna", lugarLivre(w, "taverna", {30, 27}));
                const std::string m = w.construir("moradia", lugarLivre(w, "moradia", {44, 27}));
                verificar(!t.empty() && !m.empty(), "taverna e moradia começaram");
            }
            if (quadro_ == 10) proxima();
            return;
        case 6:  // painel do reino e impostos
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_K);
            if (quadro_ == 15) in.simularToque(SDL_SCANCODE_A);  // impostos: médio → baixo
            if (quadro_ == 30) {
                verificar(cena.painelReinoAberto(), "K abre o painel do reino");
                verificar(w.estado.imposto == Imposto::Baixo, "A/D muda os impostos");
                capturar("18_painel_reino");
            }
            if (quadro_ == 35) in.simularToque(SDL_SCANCODE_K);
            if (quadro_ == 45) {
                verificar(!cena.painelReinoAberto(), "K fecha o painel");
                proxima();
            }
            return;
        case 7: {  // dormir: obras prontas e relatório da manhã
            if (quadro_ == 1) {
                const BuildingData* casa = w.reino.construcao("casa_herdeiro");
                w.jogador.pos = w.pontoPorta(*casa) + glm::vec2(0, 9);
                w.jogador.dir = Direcao::Cima;
                comidaAntes_ = w.inventario.quantidade("comida");
                popAntes_ = w.estado.populacao;
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 20) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 26) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 200) {
                verificar(cena.relatorioAberto(), "de manhã aparece o relatório");
                bool prontas = true;
                for (const auto& b : w.reino.construcoes) prontas = prontas && b.constructed;
                verificar(prontas, "as obras ficaram prontas durante a noite");
                int esperado = comidaAntes_ + 5 - popAntes_;
                // Fase 17: o que não cabe no celeiro (12 dias de consumo) estraga em parte
                if (const int cap = std::max(popAntes_, 8) * 12; esperado > cap) esperado -= static_cast<int>(std::ceil((esperado - cap) * ESTRAGA_POR_NOITE));
                verificar(w.inventario.quantidade("comida") == esperado,
                          std::format("comida: {} (esperado {} = {} + 5 do campo - {} comidos)", w.inventario.quantidade("comida"), esperado,
                                      comidaAntes_, popAntes_));
                capturar("19_relatorio_manha");
            }
            if (quadro_ == 205) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 215) {
                verificar(!cena.relatorioAberto(), "E fecha o relatório");
                proxima();
            }
            return;
        }
        case 8: {  // uma semana depois: o vilarejo cresce
            if (quadro_ == 1) {
                popAntes_ = w.estado.populacao;
                for (int i = 0; i < 6; ++i) w.dormir(false);
                w.relogio.minutos = 10 * 60;
                w.posicionarMoradores();
                w.jogador.pos = {30 * 16 + 8, 24 * 16 + 12};
                w.jogador.dir = Direcao::Baixo;
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 150) {
                int aldeoes = 0;
                for (auto [e, a] : w.reg.view<Aldeao>().each()) ++aldeoes;
                verificar(w.estado.populacao > popAntes_, std::format("a população cresceu: {} -> {}", popAntes_, w.estado.populacao));
                // O mercador é visitante: não é um dos moradores que contam na população
                const int moradores = static_cast<int>(std::ranges::count_if(ctx_.dados.npcs, [](const auto& n) { return !n.second.visitante(); }));
                verificar(aldeoes == w.estado.populacao - moradores,
                          std::format("{} aldeões andando pelo vilarejo", aldeoes));
                capturar("20_vilarejo_crescendo");
                proxima();
            }
            return;
        }
        case 9: {  // fase 6: Oswin oferece a missão
            const entt::entity oswin = w.morador("oswin");
            if (quadro_ == 1) {
                w.relogio.minutos = 9 * 60;
                w.posicionarMoradores();
                w.reg.get<Agenda>(oswin).dormindo = false;
                w.reg.get<Movimento>(oswin).caminho.clear();
                w.jogador.pos = w.reg.get<Posicao>(oswin).v + glm::vec2(0, 14);
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 8) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ > 20 && cena.conversa() && quadro_ % 10 == 0) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ > 30 && !cena.conversa()) {
                verificar(w.missoes.contains("limpar_estrada"), "Oswin entrega a missão Limpar a Estrada");
                capturar("21_missao_aceita");
                proxima();
            }
            if (quadro_ > 800) verificar(false, "conversa com Oswin terminou"), terminar();
            return;
        }
        case 10:  // andar até a saída leste e entrar na floresta
            if (quadro_ == 1) {
                w.jogador.pos = {60 * 16 + 8, 19 * 16 + 12};
                w.jogador.dir = Direcao::Direita;
                in.simularSegurar(SDL_SCANCODE_D, true);
            }
            if (w.regiaoAtual == "floresta" && !trocouRegiao_) {
                trocouRegiao_ = true;
                in.limparSimulacao();
                quadro_ = 1000;  // marca: chegou
            }
            if (quadro_ == 1030) {
                verificar(true, "andar até a borda leste leva à Floresta Amaldiçoada");
                capturar("22_floresta");
                proxima();
            }
            if (quadro_ == 300) verificar(false, "chegou à floresta"), terminar();
            return;
        case 11: {  // combate de verdade: J até cinco sombras caírem
            if (quadro_ == 1) abatesAntes_ = w.abates["sombra"], alvo_ = entt::null;
            if (!w.reg.valid(alvo_)) {
                if (w.abates["sombra"] - abatesAntes_ >= 5) {
                    verificar(w.missoes.at("limpar_estrada").concluida, "5 sombras derrotadas: missão cumprida");
                    proxima();
                    return;
                }
                alvo_ = inimigoMaisPerto(w, "sombra");
                if (alvo_ == entt::null) verificar(false, "ainda havia sombras"), terminar();
                return;
            }
            if (quadro_ % 18 == 0) {
                w.jogador.pos = w.reg.get<Posicao>(alvo_).v + glm::vec2(0, 12);
                w.jogador.dir = Direcao::Cima;
                w.jogador.vida = w.jogador.vidaMax;
                in.simularToque(SDL_SCANCODE_J);
            }
            if (quadro_ == 26) capturar("23_combate");
            if (quadro_ > 3000) verificar(false, "combate terminou a tempo"), terminar();
            return;
        }
        case 12: {  // levar dano e comer
            if (quadro_ == 1) {
                const entt::entity lobo = inimigoMaisPerto(w, "lobo");
                w.jogador.vida = w.jogador.vidaMax;
                w.jogador.pos = w.reg.get<Posicao>(lobo).v + glm::vec2(6, 0);
            }
            if (quadro_ == 20) {
                verificar(w.jogador.vida < w.jogador.vidaMax, std::format("o lobo fere o herói (vida {})", w.jogador.vida));
                w.jogador.pos = {3 * 16 + 8, 17 * 16 + 12};  // foge para a entrada
                capturar("24_ferido");
            }
            if (quadro_ == 30) {
                vidaAntes_ = w.jogador.vida;
                in.simularToque(SDL_SCANCODE_H);
            }
            if (quadro_ == 40) {
                verificar(w.jogador.vida > vidaAntes_, std::format("H come e recupera vida ({} -> {})", vidaAntes_, w.jogador.vida));
                proxima();
            }
            return;
        }
        case 13: {  // a cripta e o Cavaleiro Caído
            if (quadro_ == 1) {
                w.jogador.pos = {46 * 16 + 8, 5 * 16 + 12};  // em cima da escada
            }
            if (quadro_ == 10) {
                verificar(w.regiaoAtual == "cripta", "a escada leva à cripta");
                // Recompensa que se ganharia com mais horas de jogo
                w.equip.possuidos.insert("espada_linhagem");
                w.equip.arma = "espada_linhagem";
                alvo_ = inimigoMaisPerto(w, "cavaleiro_caido");
            }
            if (quadro_ == 40) capturar("25_cripta");
            if (quadro_ > 40) {
                if (w.reg.valid(alvo_)) {
                    if (quadro_ % 18 == 0) {
                        w.jogador.pos = w.reg.get<Posicao>(alvo_).v + glm::vec2(0, 16);
                        w.jogador.dir = Direcao::Cima;
                        w.jogador.vida = w.jogador.vidaMax;
                        in.simularToque(SDL_SCANCODE_J);
                    }
                    if (quadro_ == 80) capturar("26_chefe");
                } else if (quadro_ < 5000) {
                    verificar(w.marcos.contains("chefe_cavaleiro_caido"), "o Cavaleiro Caído foi derrotado");
                    bool caindo = false;
                    for (auto [e, c] : w.reg.view<const Caindo>().each()) caindo |= c.tipo == "cavaleiro_caido";
                    verificar(caindo, "o chefe derrotado tomba antes de sumir (1.32)");
                    w.jogador.pos.y += 34;  // abre espaço para ver a queda
                    quadro_ = 5000;
                } else {
                    w.jogador.vida = w.jogador.vidaMax;
                    if (quadro_ == 5012) capturar("26b_chefe_de_joelhos");
                    if (quadro_ == 5060) capturar("26c_chefe_tombado");
                    if (quadro_ >= 5240) {
                        verificar(w.reg.view<Caindo>().empty(), "o corpo some depois da queda");
                        proxima();
                    }
                }
            }
            if (quadro_ > 4000 && quadro_ < 5000) verificar(false, "luta com o chefe terminou"), terminar();
            return;
        }
        case 14: {  // cair em combate: acorda em casa no dia seguinte
            if (quadro_ == 1) {
                diaAntes_ = w.relogio.dia;
                const entt::entity e = inimigoMaisPerto(w, "esqueleto");
                w.jogador.vida = 1;
                w.jogador.invulneravel = 0.0f;
                w.jogador.pos = w.reg.get<Posicao>(e).v + glm::vec2(5, 0);
            }
            if (quadro_ == 200) {
                verificar(w.noVilarejo() && w.jogador.vida == w.jogador.vidaMax && w.relogio.dia == diaAntes_ + 1,
                          "derrotado, acorda em casa no dia seguinte com a vida cheia");
                capturar("27_derrota_relatorio");
            }
            if (quadro_ == 205) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 215) proxima();
            return;
        }
        case 15: case 16: case 17: {  // fase 7: as eras (mesma vista da praça, de dia)
            const int era = etapa_ - 14;
            if (quadro_ == 1) {
                w.reino.eraForcada = era;
                w.reino.eraVisual = static_cast<float>(era);
                w.relogio.minutos = 10 * 60;
                w.posicionarMoradores();
                w.jogador.pos = {31 * 16 + 8, 24 * 16 + 12};
                w.jogador.dir = Direcao::Baixo;
            }
            if (quadro_ == 60 && era == 1) capturar("28_anuncio_era");
            if (quadro_ == 330) {
                verificar(w.eraNoTile({31, 20}) == era && w.eraNoTile({5, 35}) == era, std::format("o vilarejo inteiro chegou à era {}", era));
                // 1.26: o abandono some no Despertar; as flores chegam no Reino Renascido; os postes de cristal, na Alta Fantasia
                std::map<std::string, int> vistos;
                for (auto [e, p, v, en] : w.reg.view<const Posicao, const Visual, const Enfeite>().each())
                    if (w.enfeiteNaEra(en, p.v)) ++vistos[v.sprite];
                verificar(vistos["entulho"] == 0, std::format("na era {} o entulho da Queda já foi embora", era));
                if (era >= 2) verificar(vistos["canteiro_flores_0"] + vistos["canteiro_flores_1"] == 4, "os canteiros de flores enfeitam a praça");
                if (era == 3) verificar(vistos["poste_cristal"] == 3, "os postes de cristal acendem a estrada");
                capturar(std::format("29_era_{}", era));
                proxima();
            }
            return;
        }
        case 18:  // Alta Fantasia à noite, com o dragão
            if (quadro_ == 1) {
                w.relogio.minutos = 21 * 60 + 30;
                cena.chamarDragao();
            }
            if (quadro_ == 120) {
                verificar(cena.dragaoVoando(), "o dragão sobrevoa o reino na Alta Fantasia");
                capturar("30_era_3_noite_dragao");
                proxima();
            }
            return;
        case 19:  // meio da transição: a onda de mudança, vista de perto
            if (quadro_ == 1) {
                w.reino.eraForcada = 2;
                w.reino.eraVisual = 1.5f;
                w.relogio.minutos = 11 * 60;
                w.jogador.pos = {40 * 16 + 8, 22 * 16 + 12};
            }
            if (quadro_ == 5) w.reino.eraVisual = 1.5f;  // segura no meio do caminho para a captura
            if (quadro_ == 8) {
                verificar(w.eraNoTile({22, 17}) == 2 && w.eraNoTile({60, 34}) == 1, "a transformação avança em onda a partir da casa");
                capturar("31_onda_de_transformacao");
                proxima();
            }
            return;
        // ---------- Fase 9: Crônicas, títulos, fragmentos, mercador e monumentos ----------
        case 20: {  // o livro das Crônicas
            auto temPagina = [&](const std::string& m) {
                return std::ranges::any_of(w.cronicas, [&](const EntradaCronica& c) { return c.marco == m; });
            };
            if (quadro_ == 1) {
                w.relogio.minutos = 10 * 60;
                verificar(temPagina("chegada") && temPagina("casa_reconstruida") && temPagina("chefe_cavaleiro_caido") && temPagina("era:3"),
                          std::format("as Crônicas registraram a jornada ({} páginas)", w.cronicas.size()));
                verificar(w.marcos.contains("titulo:libertador"), "o herdeiro virou " + w.nomeTitulo());
                in.simularToque(SDL_SCANCODE_C);
            }
            if (quadro_ == 20) {
                verificar(cena.cronicasAbertas(), "C abre as Crônicas");
                capturar("32_cronicas");
            }
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_D);
            if (quadro_ == 40) capturar("33_fragmentos");
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_C);
            if (quadro_ == 50) {
                verificar(!cena.cronicasAbertas(), "C fecha as Crônicas");
                proxima();
            }
            return;
        }
        case 21: {  // um fragmento da Queda: a inscrição do poço (aparece na era 1)
            const PistaDef& p = *ctx_.dados.lore.pista("inscricao_poco");
            if (quadro_ == 1) {
                w.jogador.pos = {p.tile.x * 16 + 8.0f, (p.tile.y + 1) * 16 + 14.0f};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 5) {
                verificar(w.alvo().tipo == TipoInteracao::Ler, "o fragmento brilha no chão: " + w.alvo().rotulo);
                in.simularToque(SDL_SCANCODE_E);
            }
            if (quadro_ == 25) {
                verificar(cena.lendo() == p.id && w.marcos.contains("pista:" + p.id), "E lê o fragmento e o guarda nas Crônicas");
                capturar("34_leitura_fragmento");
            }
            if (quadro_ == 27) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 35) {
                verificar(cena.lendo().empty(), "E fecha a leitura");
                proxima();
            }
            return;
        }
        case 22: {  // o mercador viajante: conversa, banca e a carta selada
            const entt::entity corvin = w.morador("corvin");
            if (quadro_ == 1) {
                w.relogio.dia += (3 - w.relogio.dia % 3) % 3;  // um dia de visita
                w.relogio.minutos = 10 * 60;
                w.posicionarMoradores();
                w.inventario.definir("ouro", 200);
                verificar(!w.reg.get<Agenda>(corvin).dormindo, "com a estrada limpa, Corvin armou a banca na praça");
                posicionarJunto(w, corvin);
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            // Avança a conversa até a banca abrir
            if (quadro_ > 10 && quadro_ % 10 == 0 && cena.conversa()) in.simularToque(SDL_SCANCODE_E);
            if (!cena.lojaAberta().empty() && etapaLoja_ == 0) {
                etapaLoja_ = quadro_;
                capturar("35_banca_mercador");
                return;
            }
            if (etapaLoja_ > 0) {
                const int q = quadro_ - etapaLoja_;
                if (q == 2 || q == 4 || q == 6) in.simularToque(SDL_SCANCODE_S);  // a carta é o 4º item
                if (q == 8) in.simularToque(SDL_SCANCODE_E);
                if (q == 30) {
                    verificar(w.marcos.contains("pista:carta_selada") && w.inventario.quantidade("ouro") == 160,
                              "a carta selada custou 40 de ouro e virou fragmento");
                    capturar("36_carta_selada");
                }
                if (q == 32) in.simularToque(SDL_SCANCODE_E);
                if (q == 40) in.simularToque(SDL_SCANCODE_ESCAPE);
                if (q == 50) {
                    verificar(cena.lojaAberta().empty(), "Esc fecha a banca");
                    proxima();
                }
            }
            if (quadro_ > 600) verificar(false, "a banca do mercador abriu"), terminar();
            return;
        }
        case 23: {  // monumento: o Memorial das Cinzas guarda os fragmentos achados
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro"}) w.inventario.definir(r, 300);
                const glm::ivec2 t = lugarLivre(w, "memorial", {22, 26});
                memorial_ = w.construir("memorial", t);
                verificar(!memorial_.empty(), "o Memorial das Cinzas começou");
                w.dormir(false);
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório da manhã
            if (quadro_ == 20) {
                const BuildingData* b = w.reino.construcao(memorial_);
                verificar(b && b->constructed, "o Memorial ficou pronto durante a noite");
                w.relogio.minutos = 10 * 60;
                if (b) {
                    w.jogador.pos = w.pontoPorta(*b) + glm::vec2(0, 6);
                    w.jogador.dir = Direcao::Cima;
                }
            }
            if (quadro_ == 25) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 45) {
                verificar(cena.painelAberto() == memorial_, "E no Memorial mostra a inscrição");
                capturar("37_memorial");
            }
            if (quadro_ == 47) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 55) proxima();
            return;
        }
        // ---------- Fase 10: festival, acontecimentos raros e inverno ----------
        case 24: {  // Festival da Colheita: começa às 17:00 e o povo vai para a praça
            const auto& lugares = ctx_.dados.estacoes.festival.lugares;
            if (quadro_ == 1) {
                w.relogio.dia = 21;  // 7º dia do outono
                w.relogio.minutos = 16 * 60 + 59;
                w.posicionarMoradores();
                w.jogador.pos = {33 * 16 + 8, 25 * 16 + 12};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 150) {
                verificar(cena.cartao() == "festival", "o cartão do festival aparece quando ele começa");
                capturar("37b_cartao_festival");
            }
            if (quadro_ == 720) {  // uns 12 s: tempo de todo mundo atravessar o vilarejo a pé
                int naFesta = 0;
                for (auto [e, m, p] : w.reg.view<const Morador, const Posicao>().each()) {
                    const glm::ivec2 t{static_cast<int>(p.v.x) / 16, static_cast<int>(p.v.y) / 16};
                    for (const glm::ivec2 l : lugares) naFesta += glm::length(glm::vec2(t - l)) <= 1.5f;
                }
                verificar(w.festivalAgora() && w.marcos.contains(std::format("festival_era{}:1", static_cast<int>(w.reino.eraAlvo()))),
                          "às 17:00 o Festival da Colheita começa e entra nas Crônicas");
                verificar(naFesta >= 4, std::format("os moradores foram para a praça ({} perto da fogueira)", naFesta));
                capturar("38_festival");
            }
            if (quadro_ == 722) {
                w.relogio.minutos = 21 * 60;
                w.posicionarMoradores();
            }
            if (quadro_ == 870) {
                capturar("39_festival_noite");
                proxima();
            }
            return;
        }
        case 25: case 26: case 27: {  // as três noites raras: Lua de Sangue, aurora e chuva de meteoros
            static const char* ids[] = {"lua_sangue", "aurora", "meteoros"};
            static const char* fotos[] = {"40_lua_de_sangue", "41_aurora", "42_meteoros"};
            const std::string id = ids[etapa_ - 25];
            if (quadro_ == 1) {
                int dia = -1;
                for (int d = w.relogio.dia + 1; d < w.relogio.dia + 2000 && dia < 0; ++d)
                    if (const EventoDef* ev = w.eventoDoDia(d); ev && ev->id == id) dia = d;
                verificar(dia > 0, "existe uma noite de " + id);
                if (dia > 0) w.relogio.dia = dia;
                w.relogio.minutos = 21 * 60 + 30;
                w.posicionarMoradores();
                w.jogador.pos = {31 * 16 + 8, 24 * 16 + 12};
            }
            if (quadro_ == 120) {
                verificar(w.eventoAgora(id), "à noite começa: " + id);
                if (id == "lua_sangue") verificar(w.luzAmbiente().r > w.luzAmbiente().b, "a Lua de Sangue deixa a noite vermelha");
                capturar(fotos[etapa_ - 25]);
                proxima();
            }
            return;
        }
        case 28: {  // a estrela caída: recolher na manhã seguinte
            if (quadro_ == 1) {
                diaAntes_ = w.relogio.dia;
                ouroAntes_ = 0;
                w.dormir(false);
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório da manhã
            if (quadro_ == 20) {
                entt::entity estrela = entt::null;
                for (auto [e, m] : w.reg.view<Meteorito>().each()) estrela = e;
                verificar(estrela != entt::null, "uma estrela caiu perto do vilarejo");
                if (estrela != entt::null) {
                    w.jogador.pos = w.reg.get<Posicao>(estrela).v + glm::vec2(0, 12);
                    w.jogador.dir = Direcao::Cima;
                }
                ouroAntes_ = w.inventario.quantidade("ouro");
            }
            if (quadro_ == 24) capturar("43_estrela_caida");
            if (quadro_ == 26) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 50) {
                verificar(w.inventario.quantidade("ouro") == ouroAntes_ + 40 && w.marcos.contains(std::format("meteorito:{}", diaAntes_)),
                          "E recolhe a estrela (+40 de ouro)");
                proxima();
            }
            return;
        }
        case 29: {  // inverno: neve, hortas fracas e criaturas mais fortes (painel K mostra)
            if (quadro_ == 1) {
                w.relogio.dia = 4 * 7 * ((w.relogio.dia - 1) / 28) + 23;  // 2º dia do inverno deste ano
                w.relogio.minutos = 11 * 60;
                w.posicionarMoradores();
                w.jogador.pos = {31 * 16 + 8, 24 * 16 + 12};
            }
            if (quadro_ == 240) {
                verificar(w.relogio.estacao() == Estacao::Inverno && w.forcaInimigos() > 1.2f, "no inverno as criaturas ficam mais fortes");
                capturar("44_inverno");
            }
            if (quadro_ == 242) in.simularToque(SDL_SCANCODE_K);
            if (quadro_ == 260) capturar("45_painel_reino_inverno");
            if (quadro_ == 262) in.simularToque(SDL_SCANCODE_K);
            if (quadro_ == 270) proxima();
            return;
        }
        // ---------- Fase 11: regiões vivas, a floresta purificada, as minas e o golem ----------
        case 30: {  // painel R: as terras de fora do vilarejo
            if (quadro_ == 1) {
                w.relogio.dia = 30;  // primavera do ano 2 (sem neve nas capturas)
                w.relogio.minutos = 10 * 60;
                w.posicionarMoradores();
                w.jogador.pos = {31 * 16 + 8, 24 * 16 + 12};
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 20) {
                verificar(cena.painelRegioesAberto(), "R abre as Terras do Reino");
                capturar("46_painel_regioes");
            }
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 30) {
                verificar(!cena.painelRegioesAberto(), "R fecha o painel");
                proxima();
            }
            return;
        }
        case 31: {  // o Coração da Floresta: com pouca corrupção, E purifica a floresta
            w.jogador.vida = w.jogador.vidaMax;
            if (quadro_ == 1) {
                w.entrarRegiao("floresta", {27, 12}, Direcao::Cima);
                // Equivale a uns dias caçando criaturas na floresta (cada uma tira 1,5 de corrupção)
                w.estadoRegioes.at("floresta").corrupcao = 20.0f;
                std::vector<entt::entity> perto;  // as das ruínas já tinham sido vencidas
                for (auto [e, p, i] : w.reg.view<Posicao, Inimigo>().each())
                    if (glm::distance(p.v, glm::vec2(27 * 16 + 8, 11 * 16)) < 170.0f) perto.push_back(e);
                w.reg.destroy(perto.begin(), perto.end());
            }
            if (quadro_ <= 172) {  // parado diante do altar, meio de lado (para o altar aparecer na captura)
                w.jogador.pos = {27 * 16 - 7, 11 * 16 + 14};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 170) {
                verificar(w.alvo().tipo == TipoInteracao::Usar, "o altar aparece como alvo: " + w.alvo().rotulo);
                capturar("47_coracao_corrompido");
            }
            if (quadro_ == 172) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 190) {
                verificar(w.marcos.contains("purificou:floresta") && w.nomeRegiao("floresta") == "Floresta Encantada",
                          "E no Coração purifica: Floresta Encantada");
                verificar(w.eraNoTile({20, 20}) == 3 && !w.regiaoHostil(), "a floresta purificada fica clara e em paz");
            }
            if (quadro_ == 191) w.jogador.pos = {24 * 16 + 8, 18 * 16 + 12};  // um passo atrás, para ver o altar
            if (quadro_ == 360) {
                capturar("48_floresta_encantada");
                proxima();
            }
            return;
        }
        case 32: {  // a passagem desabada: escorar com madeira e descer às minas
            w.jogador.vida = w.jogador.vidaMax;
            if (quadro_ == 1) {
                w.jogador.pos = {29 * 16 + 8, 33 * 16 + 12};
                w.jogador.dir = Direcao::Baixo;
                w.inventario.definir("madeira", World::MADEIRA_ENTULHO);
            }
            if (quadro_ == 20) capturar("49_passagem_minas");
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 40) {
                verificar(w.marcos.contains("minas_abertas") && w.inventario.quantidade("madeira") == 0, "15 de madeira escoram a passagem");
                in.simularSegurar(SDL_SCANCODE_S, true);
            }
            if (w.regiaoAtual == "minas" && quadro_ < 1000) {
                in.limparSimulacao();
                quadro_ = 1000;
            }
            if (quadro_ == 1060) {
                verificar(w.nomeRegiao("minas") == "Minas Abandonadas", "a trilha desce às Minas Abandonadas");
                capturar("50_minas");
                proxima();
            }
            if (quadro_ == 400) verificar(false, "chegou às minas"), terminar();
            return;
        }
        case 33: {  // um veio de cristal e o Golem de Cinzas, que se rende
            w.jogador.vida = w.jogador.vidaMax;
            if (quadro_ == 1) {
                w.jogador.pos = {20 * 16 + 8, 19 * 16 + 12};
                w.jogador.dir = Direcao::Cima;
                for (auto [e, i] : w.reg.view<Inimigo>().each())
                    if (i.tipo == "aranha") i.perseguindo = false, i.origem = i.destino = w.reg.get<Posicao>(e).v;
            }
            if (quadro_ % 24 == 0 && quadro_ <= 120) {
                w.jogador.pos = {20 * 16 + 8, 19 * 16 + 12};
                w.jogador.dir = Direcao::Cima;
                in.simularToque(SDL_SCANCODE_E);
            }
            if (quadro_ == 60) capturar("51_veio_cristal");
            if (quadro_ == 140) {
                verificar(w.inventario.quantidade("cristal") >= 1, std::format("o veio rendeu cristal ({})", w.inventario.quantidade("cristal")));
                alvo_ = inimigoMaisPerto(w, "golem_cinzas");
                verificar(alvo_ != entt::null, "o Golem de Cinzas guarda o fundo das minas");
                if (alvo_ != entt::null) w.reg.get<Inimigo>(alvo_).vida = 70;  // a luta inteira levaria minutos
            }
            if (quadro_ > 140 && cena.escolhaAberta().empty()) {
                if (alvo_ == entt::null || !w.reg.valid(alvo_)) verificar(false, "o golem existe até a decisão"), terminar();
                else if (quadro_ % 18 == 0) {
                    w.jogador.pos = w.reg.get<Posicao>(alvo_).v + glm::vec2(0, 16);
                    w.jogador.dir = Direcao::Cima;
                    in.simularToque(SDL_SCANCODE_J);
                }
                if (quadro_ == 170) capturar("52_golem");
            }
            if (!cena.escolhaAberta().empty() && !escolhaAbriu_) {
                escolhaAbriu_ = true;
                quadro_ = 2000;
            }
            if (quadro_ == 2030) {
                verificar(cena.escolhaAberta() == "golem_cinzas" && w.reg.get<Inimigo>(alvo_).rendido, "com 30% da vida o golem se rende e pede uma decisão");
                capturar("53_escolha_golem");
                proxima();
            }
            if (quadro_ == 1500) verificar(false, "o golem se rendeu a tempo"), terminar();
            return;
        }
        case 34: {  // devolver a luz ao cristal (o rito aprendido na floresta): Minas Arcanas
            w.jogador.vida = w.jogador.vidaMax;
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_S);  // 2ª opção: purificar
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 30) {
                verificar(cena.escolhaAberta().empty() && w.marcos.contains("escolha:golem_cinzas:purificar"), "E decide: o golem é purificado");
                bool guardiao = false;
                for (auto [e, v] : w.reg.view<const EnfeiteRegiao, const Visual>().each()) guardiao = guardiao || v.sprite == "guardiao_cristal";
                verificar(w.nomeRegiao("minas") == "Minas Arcanas" && guardiao, "as Minas Arcanas ganham o Guardião de Cristal");
                w.jogador.pos = {25 * 16 + 8, 27 * 16 + 4};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 260) {
                verificar(!cena.dragaoNoCeu(), "o dragão não voa dentro das minas");
                capturar("54_minas_arcanas");
                proxima();
            }
            return;
        }
        case 35: {  // as terras depois de tudo: duas regiões no painel R
            if (quadro_ == 1) {
                w.dormir(false);
                w.relogio.minutos = 10 * 60;
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório da manhã
            if (quadro_ == 20) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 40) {
                verificar(cena.painelRegioesAberto(), "R mostra as duas terras");
                capturar("55_terras_do_reino");
            }
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 50) proxima();
            return;
        }
        case 36: {  // mouse: clique numa opção do menu de pausa e ataque virado para o cursor
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 15) in.simularMouse({320, 160});  // passa por cima de "Salvar" (2ª opção)
            if (quadro_ == 25) {
                verificar(cena.pausado(), "Esc abre a pausa");
                capturar("56_pausa_mouse");
            }
            if (quadro_ == 27) in.simularClique(ke::BotaoMouse::Esquerdo, {320, 144});  // "Continuar"
            if (quadro_ == 35) {
                verificar(!cena.pausado(), "clicar em Continuar fecha a pausa");
                w.jogador.pos = {31 * 16 + 8, 24 * 16 + 12};
                w.jogador.dir = Direcao::Direita;
                w.jogador.acao = 0.0f;
            }
            if (quadro_ == 45) in.simularClique(ke::BotaoMouse::Esquerdo, {20, 180});  // bem à esquerda do herói
            if (quadro_ == 47) {
                verificar(w.jogador.dir == Direcao::Esquerda && w.jogador.atacando, "o clique esquerdo ataca virado para o cursor");
                proxima();
            }
            return;
        }
        // ---------- Fase 12: o Conselho Real e as decisões ----------
        case 37: {  // G: três cargos já nomeados; o Marechal o herdeiro escolhe com A/D e E
            if (quadro_ == 1) {
                verificar(w.conselhoFormado(), "com as obras de pé, o povo pediu um Conselho Real");
                w.decisaoPendente.clear();
                for (const auto& [c, npc] : {std::pair{"tesoureiro", "edda"}, {"intendente", "tilda"}, {"obras", "bram"}}) w.nomear(c, npc);
                w.nomear("marechal", "");
                w.relogio.minutos = 10 * 60;
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_G);
            // vago → Bram → Edda → Maelis → Oswin
            if (quadro_ == 10 || quadro_ == 12 || quadro_ == 14 || quadro_ == 16) in.simularToque(SDL_SCANCODE_D);
            if (quadro_ == 25) {
                verificar(cena.conselhoAberto(), "G abre o Conselho Real");
                capturar("57_conselho_escolhendo");
            }
            if (quadro_ == 27) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 40) {
                verificar(w.ocupante("marechal") == "oswin", "A/D e E nomeiam Oswin Marechal");
                verificar(w.resumo().seguranca > 0, std::format("o Marechal traz segurança ({})", w.resumo().seguranca));
                capturar("58_conselho");
            }
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_G);
            if (quadro_ == 50) {
                verificar(!cena.conselhoAberto(), "G fecha o conselho");
                proxima();
            }
            return;
        }
        case 38: {  // o caso chega de manhã, abre depois do relatório, e a decisão vira lei
            if (quadro_ == 1) {
                w.dormir(false);
                w.trazerDecisao("lenhadores");  // a mesa do conselho naquela manhã
                w.inventario.definir("ouro", 200);
                lealdadeAntes_ = w.lealdade.at("oswin");
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório da manhã
            if (quadro_ == 30) {
                verificar(cena.decisaoAberta(), "o caso do conselho abre depois do relatório");
                capturar("59_decisao");
            }
            if (quadro_ == 32) in.simularToque(SDL_SCANCODE_E);  // 1ª opção: a patrulha
            if (quadro_ == 50) {
                verificar(!cena.decisaoAberta() && w.leis.contains("patrulha") && w.inventario.quantidade("ouro") == 160,
                          "E decide: a patrulha vira lei (custou 40 de ouro)");
                verificar(w.lealdade.at("oswin") > lealdadeAntes_, "Oswin, que pediu a patrulha, ficou mais leal");
                in.simularToque(SDL_SCANCODE_G);
            }
            if (quadro_ == 65) capturar("60_conselho_com_lei");
            if (quadro_ == 67) in.simularToque(SDL_SCANCODE_G);
            if (quadro_ == 75) proxima();
            return;
        }
        // ---------- Fase 13: a Muralha Leste e a batalha no portão ----------
        case 39: {  // E na muralha em ruínas: reconstruir como paliçada; e uma torre e um posto atrás dela
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro"}) w.inventario.definir(r, 400);
                w.relogio.minutos = 10 * 60;
                const BuildingData* m = w.muralha();
                verificar(m && m->level == 1 && w.portaoVidaMax() == 0, "a Muralha Leste começa em ruínas");
                if (m) {
                    w.jogador.pos = w.pontoPorta(*m) + glm::vec2(-6, 0);
                    w.jogador.dir = Direcao::Direita;
                }
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 25) {
                verificar(cena.painelAberto() == "muralha_leste", "E na muralha abre o painel");
                capturar("61_muralha_em_ruinas");
            }
            if (quadro_ == 27) in.simularToque(SDL_SCANCODE_E);  // Reconstruir
            if (quadro_ == 120) {
                verificar(w.muralha()->level == 2 && w.portaoVida == 150, "a paliçada fecha a estrada com um portão de 150 de vida");
                const std::string t = w.construir("torre", lugarLivre(w, "torre", {56, 14}));
                const std::string p = w.construir("posto_guarda", lugarLivre(w, "posto_guarda", {55, 23}));
                verificar(!t.empty() && !p.empty(), "uma torre e um posto da guarda atrás da muralha");
                w.jogador.pos = {57 * 16 + 8, 19 * 16 + 14};
                w.jogador.dir = Direcao::Direita;
            }
            if (quadro_ == 140) {
                capturar("62_palicada");
                proxima();
            }
            return;
        }
        case 40: {  // de manhã, os batedores avisam: a horda vem em alguns dias
            if (quadro_ == 1) {
                w.proximaHorda = 0;
                w.estado.populacao = std::max(w.estado.populacao, ctx_.dados.defesa.populacaoMin);
                w.relogio.dia = std::max(w.relogio.dia, ctx_.dados.defesa.diaMin);
                diaAntes_ = w.relogio.dia;
                w.dormir(false);
            }
            if (quadro_ == 20) {
                verificar(w.hordaDia > w.relogio.dia, std::format("os batedores avisaram a horda para o dia {} (hoje é {})", w.hordaDia, w.relogio.dia));
                capturar("63_aviso_da_horda");
            }
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 30) proxima();
            return;
        }
        case 41: {  // às 20:00 a horda chega; torre, soldados e o herdeiro lutam no portão
            if (quadro_ == 1) {
                w.relogio.dia = w.hordaDia;
                w.relogio.minutos = 20 * 60 - 1.0f;
                w.posicionarMoradores();
                w.jogador.pos = {58 * 16 + 8, 19 * 16 + 14};
                w.jogador.dir = Direcao::Direita;
                ouroAntes_ = w.inventario.quantidade("ouro");
            }
            if (quadro_ == 90) {
                verificar(w.emBatalha() && w.criaturasDaHorda() > 0 && w.soldadosNoPortao() > 0,
                          std::format("a horda chegou ao portão ({} criaturas, {} soldados)", w.criaturasDaHorda(), w.soldadosNoPortao()));
                capturar("64_batalha_no_portao");
            }
            if (quadro_ > 90 && w.emBatalha() && quadro_ % 18 == 0) {
                // O herdeiro vai à criatura mais perto do portão e golpeia
                entt::entity alvo = entt::null;
                float d = 1e9f;
                for (auto [e, p, i] : w.reg.view<Posicao, Inimigo>().each())
                    if (i.horda && glm::distance(p.v, w.jogador.pos) < d) d = glm::distance(p.v, w.jogador.pos), alvo = e;
                if (alvo != entt::null) {
                    w.jogador.pos = w.reg.get<Posicao>(alvo).v + glm::vec2(0, 12);
                    w.jogador.dir = Direcao::Cima;
                    w.jogador.vida = w.jogador.vidaMax;
                    in.simularToque(SDL_SCANCODE_J);
                }
            }
            if (quadro_ > 90 && !w.emBatalha() && quadro_ < 5000) {
                verificar(w.marcos.contains("horda:1") || w.marcos.contains("horda_saqueada:1"), "a primeira horda foi vencida e entrou nas Crônicas");
                verificar(w.inventario.quantidade("ouro") > ouroAntes_, "a vitória rende ouro");
                quadro_ = 5000;
            }
            if (quadro_ == 5040) {
                capturar("65_depois_da_batalha");
                proxima();
            }
            if (quadro_ == 3000) verificar(false, "a batalha terminou a tempo"), terminar();
            return;
        }
        // ---------- Fase 14: a guilda, uma expedição e as relíquias ----------
        case 42: {  // com o reino estável, a guilda é construída; de manhã chegam os aventureiros
            if (quadro_ == 1) {
                w.marcar("estabilidade");  // o roteiro tem um reino grande e feliz; aqui não espera a manhã certa
                for (const char* r : {"madeira", "pedra", "ouro"}) w.inventario.definir(r, 400);
                w.inventario.definir("comida", 200);
                guilda_ = w.construir("guilda", lugarLivre(w, "guilda", {44, 25}));
                verificar(!guilda_.empty(), "a guilda começou (reino estável)");
                w.dormir(false);
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 20) {
                verificar(w.nivelGuilda() == 1 && w.aventureiros.size() == 3, std::format("a guilda ficou pronta com {} aventureiros", w.aventureiros.size()));
                w.relogio.minutos = 10 * 60;
                if (const BuildingData* b = w.reino.construcao(guilda_)) {
                    w.jogador.pos = w.pontoPorta(*b) + glm::vec2(0, 6);
                    w.jogador.dir = Direcao::Cima;
                }
            }
            if (quadro_ == 25) in.simularToque(SDL_SCANCODE_E);  // painel da construção
            if (quadro_ == 35) in.simularToque(SDL_SCANCODE_S);  // Reconstruir → Abrir a guilda
            if (quadro_ == 40) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 60) {
                verificar(cena.guildaAberta(), "\"Abrir a guilda\" abre o painel dos aventureiros");
                capturar("66_guilda_destinos");
            }
            if (quadro_ == 62) proxima();
            return;
        }
        case 43: {  // Ruínas do Vale com Kael e Ysolde
            if (quadro_ == 2) in.simularToque(SDL_SCANCODE_E);   // destino 1: Ruínas do Vale
            if (quadro_ == 8) in.simularToque(SDL_SCANCODE_E);   // Kael
            if (quadro_ == 12) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_E);  // Ysolde
            if (quadro_ == 20 || quadro_ == 24) in.simularToque(SDL_SCANCODE_S);  // até "Partir"
            if (quadro_ == 35) capturar("67_grupo_da_expedicao");
            if (quadro_ == 37) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 50) {
                verificar(w.expedicao.destino == "ruinas_vale" && w.expedicao.grupo.size() == 2, "a expedição partiu com Kael e Ysolde");
                in.simularToque(SDL_SCANCODE_ESCAPE);
            }
            if (quadro_ == 60) {
                verificar(!cena.guildaAberta(), "Esc fecha a guilda");
                proxima();
            }
            return;
        }
        case 44: {  // dois dias depois, a volta no relatório da manhã
            if (quadro_ == 1) {
                diaAntes_ = w.expedicao.volta;
                while (w.relogio.dia < diaAntes_ - 1) w.dormir(false);
                w.dormir(false);  // a manhã da volta (o relatório desta fica na tela)
            }
            if (quadro_ == 20) {
                const bool voltou = std::ranges::any_of(w.ultimoRelatorio.notas, [](const std::string& n) { return n.find("A expedição a Ruínas do Vale Cinzento voltou") != std::string::npos; });
                verificar(voltou && w.expedicao.destino.empty(), "a expedição voltou e contou como foi no relatório");
                capturar("68_volta_da_expedicao");
            }
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 30) proxima();
            return;
        }
        case 45: {  // relíquias: expor a Coroa de Ferro Negro revela a maldição
            if (quadro_ == 1) {
                w.ganharReliquia("diario_rainha");
                w.ganharReliquia("coroa_ferro");
                for (auto& r : w.reliquias) r.exposta = false;
                if (const BuildingData* b = w.reino.construcao(guilda_)) {
                    w.jogador.pos = w.pontoPorta(*b) + glm::vec2(0, 6);
                    w.jogador.dir = Direcao::Cima;
                }
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 12) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_E);  // Abrir a guilda
            if (quadro_ == 22 || quadro_ == 26) in.simularToque(SDL_SCANCODE_D);  // aba das relíquias
            if (quadro_ == 30) in.simularToque(SDL_SCANCODE_S);  // a coroa
            if (quadro_ == 40) capturar("69_reliquias");
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_E);  // expor
            if (quadro_ == 60) {
                const EstadoReliquia* c = w.estadoReliquia("coroa_ferro");
                verificar(c && c->exposta && c->conhecida, "exposta, a Coroa de Ferro Negro revela a maldição");
                capturar("70_maldicao");
            }
            if (quadro_ == 62) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 70) proxima();
            return;
        }
        // ---------- Fase 15: a horta, a pesca, o fogão, os animais e um presente ----------
        case 46: {  // horta: plantar com E, regar, ver crescer e colher (no verão, tudo cresce)
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);  // caso do conselho: fica para depois
            const auto& pos = ctx_.dados.cotidiano.canteiros;
            auto base = [&](int i) { return glm::vec2(pos[i].x * 16.0f + 8.0f, pos[i].y * 16.0f + 14.0f); };
            if (quadro_ == 1) {
                while (!(w.relogio.estacao() == Estacao::Verao && w.relogio.diaDaEstacao() == 1)) ++w.relogio.dia;
                w.relogio.minutos = 9 * 60;
                for (auto& c : w.canteiros) c = {};
                w.inventario.definir("semente_nabo", 4);
                w.inventario.definir("semente_trigo", 1);
                w.inventario.definir("semente_abobora", 1);
                w.inventario.definir("nabo", 0);
                diante(w, base(0));
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);  // planta
            if (quadro_ == 15) verificar(w.canteiros[0].cultura == "nabo", "E no canteiro vazio planta a semente da estação");
            if (quadro_ == 20) in.simularToque(SDL_SCANCODE_E);  // rega
            if (quadro_ == 30) {
                verificar(w.canteiros[0].regadoDia == w.relogio.dia, "E de novo rega o canteiro");
                // Os outros três já com idades diferentes, para ver os estágios
                w.canteiros[1] = {"trigo", 2, 0, false};
                w.canteiros[2] = {"abobora", 2, 0, false};
                w.canteiros[3] = {"nabo", 0, 0, false};
                for (int i = 1; i < 4; ++i) w.usarCanteiro(i);
                diante(w, base(1) + glm::vec2(8, 0));
            }
            if (quadro_ == 40) capturar("71_horta");
            if (quadro_ == 42) {
                for (int d = 0; d < 2; ++d) {
                    for (int i = 0; i < 4; ++i)
                        if (!w.canteiros[i].maduro && w.canteiros[i].regadoDia != w.relogio.dia) w.usarCanteiro(i);
                    w.dormir(false);
                }
            }
            if (quadro_ == 55) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 65) {
                int maduros = 0;
                for (const auto& c : w.canteiros) maduros += c.maduro;
                verificar(maduros == 4, std::format("regados todo dia, {} de 4 canteiros prontos para colher", maduros));
                w.relogio.minutos = 9 * 60;
                diante(w, base(1) + glm::vec2(8, 0));
            }
            if (quadro_ == 75) capturar("72_horta_madura");
            if (quadro_ == 77) diante(w, base(0));
            if (quadro_ == 80) in.simularToque(SDL_SCANCODE_E);  // colhe
            if (quadro_ == 95) {
                verificar(w.inventario.quantidade("nabo") == 2 && w.marcos.contains("primeira_colheita"), "E colhe o nabo (+2) e a primeira colheita vai para as Crônicas");
                for (int i = 1; i < 4; ++i) w.usarCanteiro(i);
                proxima();
            }
            return;
        }
        case 47: {  // pesca: E de frente para a água, espera a mordida e puxa com o clique
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);  // caso do conselho: fica para depois
            if (quadro_ == 1) {
                w.relogio.minutos = 10 * 60;
                abatesAntes_ = 0;
                const bool achou = beiraDaAgua(w);
                verificar(achou, "há água no vilarejo para pescar");
                if (!achou) return proxima();
                comidaAntes_ = peixes(w);
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 12) verificar(w.pescando(), "E de frente para a água lança a linha");
            if (quadro_ == 25) capturar("73_pescando");
            if (quadro_ > 27 && quadro_ < 600 && w.peixeMordendo() && abatesAntes_ == 0) {
                abatesAntes_ = quadro_;
                capturar("74_mordida");
            }
            if (abatesAntes_ > 0 && quadro_ == abatesAntes_ + 3) in.simularClique(ke::BotaoMouse::Esquerdo, {340, 170});  // o clique puxa (não ataca)
            if (abatesAntes_ > 0 && quadro_ == abatesAntes_ + 15) {
                verificar(!w.pescando() && peixes(w) == comidaAntes_ + 1, std::format("o clique na hora da mordida pesca ({} peixe)", peixes(w) - comidaAntes_));
                abatesAntes_ = 0;
                proxima();
            }
            if (quadro_ == 600) verificar(false, "o peixe mordeu a tempo"), proxima();
            return;
        }
        case 48: {  // o fogão: a fogueira da praça abre a cozinha; sopa, comer pelo botão e o banquete
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);  // caso do conselho: fica para depois
            if (quadro_ == 1) {
                for (auto [e, p, i] : w.reg.view<const Posicao, const Interativo>().each())
                    if (i.acao == "cozinha") w.jogador.pos = p.v + glm::vec2(0, 14), w.jogador.dir = Direcao::Cima;
                w.inventario.definir("nabo", 2);
                for (const char* r : {"peixe", "trigo"}) w.inventario.definir(r, 3);
                w.inventario.definir("abobora", 1);
                w.inventario.definir("peixe_dourado", 1);
                w.inventario.definir("ovo", 3);
                w.jogador.vida = 40;
                vidaAntes_ = 40;
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 15) verificar(cena.cozinhaAberta(), "E na fogueira abre o fogão");
            if (quadro_ == 18) in.simularToque(SDL_SCANCODE_E);  // sopa de nabo
            if (quadro_ == 25) {
                verificar(w.inventario.quantidade("sopa_nabo") == 1 && w.inventario.quantidade("nabo") == 0, "cozinhou a sopa com os 2 nabos");
                capturar("75_cozinha");
            }
            if (quadro_ == 30) in.simularClique(ke::BotaoMouse::Esquerdo, {492, 281});  // botão "comer agora"
            if (quadro_ == 40) verificar(w.jogador.vida == vidaAntes_ + 40, std::format("o botão comer cura (+{} de vida)", w.jogador.vida - vidaAntes_));
            if (quadro_ == 45) in.simularClique(ke::BotaoMouse::Esquerdo, {200, 250});  // clique no banquete: cozinha
            if (quadro_ == 55) {
                verificar(w.inventario.quantidade("banquete") == 1, "o clique na receita do banquete cozinha");
                ouroAntes_ = static_cast<int>(w.estado.felicidade);
            }
            if (quadro_ == 58) in.simularToque(SDL_SCANCODE_F);  // servir ao povo
            if (quadro_ == 68) {
                verificar(w.inventario.quantidade("banquete") == 0 && w.marcos.contains("cozinhou:banquete"), "F serve o banquete ao povo (página nas Crônicas)");
                capturar("76_banquete");
            }
            if (quadro_ == 72) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 80) {
                verificar(!cena.cozinhaAberta(), "Esc fecha o fogão");
                proxima();
            }
            return;
        }
        case 49: {  // galinheiro e curral: de manhã chegam os bichos; carinho rende um ovo a mais
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);  // caso do conselho: fica para depois
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro"}) w.inventario.definir(r, 400);
                w.inventario.definir("comida", 200);
                w.inventario.definir("ovo", 0);
                const std::string g = w.construir("galinheiro", lugarLivre(w, "galinheiro", {23, 12}));
                const std::string c = w.construir("curral", lugarLivre(w, "curral", {27, 12}));
                verificar(!g.empty() && !c.empty(), "galinheiro e curral começaram");
                w.dormir(false);
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // relatório
            if (quadro_ == 20) {
                int galinhas = 0, vacas = 0;
                for (auto [e, a] : w.reg.view<const Animal>().each())
                    if (!a.chave.starts_with("solto#")) (a.tipo == "galinha" ? galinhas : vacas) += 1;  // 1.25: as soltas não são do reino
                verificar(galinhas == 3 && vacas == 2, std::format("prontos, chegaram {} galinhas e {} vacas", galinhas, vacas));
                w.relogio.minutos = 10 * 60;
                for (auto [e, p, a] : w.reg.view<Posicao, Animal>().each())
                    if (a.tipo == "galinha") {
                        a.espera = 30.0f;  // parada, para o carinho alcançar
                        diante(w, p.v);
                        break;
                    }
            }
            if (quadro_ == 25) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 35) {
                verificar(!w.carinhos.empty(), "E perto da galinha faz carinho");
                capturar("77_animais");
            }
            if (quadro_ == 40) {
                diaAntes_ = w.inventario.quantidade("ovo");
                w.dormir(false);
            }
            if (quadro_ == 55) {
                verificar(w.inventario.quantidade("ovo") == diaAntes_ + 4 && w.inventario.quantidade("leite") >= 2,
                          std::format("de manhã: +{} ovos (um a mais pelo carinho) e leite", w.inventario.quantidade("ovo") - diaAntes_));
                capturar("78_relatorio_animais");
            }
            if (quadro_ == 57) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 65) proxima();
            return;
        }
        case 50: {  // presente: F na conversa dá o prato favorito do Bram
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);  // caso do conselho: fica para depois
            const entt::entity bram = w.morador("bram");
            if (quadro_ == 1) {
                w.relogio.minutos = 10 * 60;
                w.inventario.definir("ensopado", 1);
                w.presenteDia.erase("bram");
                w.reg.get<Agenda>(bram).dormindo = false;
                w.reg.get<Movimento>(bram).caminho.clear();
                w.jogador.pos = w.reg.get<Posicao>(bram).v + glm::vec2(0, 14);
                w.jogador.dir = Direcao::Cima;
                popAntes_ = w.coracoesDe("bram");
            }
            if (quadro_ == 8) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 25) {
                verificar(cena.conversa() && cena.conversa()->presente == "ensopado", "a conversa oferece o presente (F dar Ensopado)");
                capturar("79_presente");
            }
            if (quadro_ == 28) in.simularToque(SDL_SCANCODE_F);
            if (quadro_ == 40) {
                verificar(w.inventario.quantidade("ensopado") == 0 && w.coracoesDe("bram") == popAntes_ + 1 && w.presenteDia.contains("bram"),
                          "F dá o favorito: +1 coração para o Bram");
                capturar("80_presente_dado");
            }
            if (quadro_ > 45 && cena.conversa() && quadro_ % 10 == 0) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ > 50 && !cena.conversa()) proxima();
            if (quadro_ == 400) verificar(false, "a conversa terminou"), proxima();
            return;
        }
        // ---------- Fase 16: o castelo, as alas e o brasão ----------
        case 51: {  // o castelo: E no portão abre o painel; "Reconstruir" levanta a Torre de Menagem
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);  // caso do conselho: fica para depois
            const BuildingData* c = w.reino.construcao("castelo");
            if (quadro_ == 1) {
                verificar(c && c->level == 1, "o castelo começa em ruínas, como construção do reino");
                for (const char* r : {"madeira", "pedra", "ouro"}) w.inventario.definir(r, 3000);
                w.inventario.definir("cristal", 60);
                w.marcar("era:2", "", true);
                w.marcar("era:3", "", true);
                w.relogio.minutos = 10 * 60;
                if (c) w.jogador.pos = w.pontoPorta(*c) + glm::vec2(0, 6), w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 15) {
                verificar(cena.painelAberto() == "castelo", "E no portão do castelo abre o painel");
                capturar("81_painel_castelo");
            }
            if (quadro_ == 18) in.simularToque(SDL_SCANCODE_E);  // Reconstruir
            if (quadro_ == 30) {
                verificar(w.nivelCastelo() == 2 && w.vagasAlas() == 1, "a Torre de Menagem subiu e abriu a primeira vaga de ala");
                w.jogador.pos.y += 40.0f;  // um passo atrás, para o castelo caber na tela
            }
            if (quadro_ == 45) capturar("82_torre_de_menagem");
            if (quadro_ == 48) {
                w.melhorarConstrucao("castelo");
                w.melhorarConstrucao("castelo");
            }
            if (quadro_ == 65) {
                verificar(w.nivelCastelo() == 4 && w.marcos.contains("castelo_n4"), "com as eras certas, o castelo chega ao Castelo Real");
                capturar("83_castelo_real");
            }
            if (quadro_ == 68) proxima();
            return;
        }
        case 52: {  // alas: tesouro pelo teclado, jardim pelo clique
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1)
                if (const BuildingData* c = w.reino.construcao("castelo")) w.jogador.pos = w.pontoPorta(*c) + glm::vec2(0, 6), w.jogador.dir = Direcao::Cima;
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 12) in.simularToque(SDL_SCANCODE_E);  // "Alas do castelo" (o primeiro, já no nível máximo)
            if (quadro_ == 20) verificar(cena.alasAbertas(), "\"Alas do castelo\" abre a lista das alas");
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_E);  // Sala do Tesouro
            if (quadro_ == 30) in.simularClique(ke::BotaoMouse::Esquerdo, {200, 165});  // Jardim Real
            if (quadro_ == 40) {
                verificar(w.alas == std::vector<std::string>{"tesouro", "jardim"}, std::format("ergueu {} alas (tesouro pelo E, jardim pelo clique)", w.alas.size()));
                capturar("84_alas");
            }
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 50) {
                verificar(!cena.alasAbertas(), "Esc fecha as alas");
                proxima();
            }
            return;
        }
        case 53: {  // o brasão: teclado e mouse no editor, salvar e ver nos estandartes e nas bandeiras
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1)
                if (const BuildingData* c = w.reino.construcao("castelo")) w.jogador.pos = w.pontoPorta(*c) + glm::vec2(0, 6), w.jogador.dir = Direcao::Cima;
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 12) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_E);  // "Brasão da linhagem"
            if (quadro_ == 24) verificar(cena.brasaoAberto(), "\"Brasão da linhagem\" abre o editor");
            // Forma redonda, partido, campo azure, leão (teclado) e depois dragão (clique na seta), símbolo prata, segundo lema
            const int passos[][2] = {{26, SDL_SCANCODE_D}, {29, SDL_SCANCODE_S}, {32, SDL_SCANCODE_D}, {35, SDL_SCANCODE_S}, {38, SDL_SCANCODE_D},
                                     {41, SDL_SCANCODE_S}, {44, SDL_SCANCODE_S}, {47, SDL_SCANCODE_D}, {50, SDL_SCANCODE_S}, {53, SDL_SCANCODE_D},
                                     {56, SDL_SCANCODE_S}, {59, SDL_SCANCODE_D}};
            for (const auto& [q, tecla] : passos)
                if (quadro_ == q) in.simularToque(static_cast<SDL_Scancode>(tecla));
            if (quadro_ == 62) in.simularClique(ke::BotaoMouse::Esquerdo, {335, 178});  // seta ">" do símbolo
            if (quadro_ == 72) capturar("85_editor_brasao");
            if (quadro_ == 75) in.simularClique(ke::BotaoMouse::Esquerdo, {265, 308});  // Salvar
            if (quadro_ == 85) {
                const Brasao esperado{"redondo", "partido", "azure", "ouro", "dragao", "prata", 1};
                verificar(!cena.brasaoAberto() && w.brasaoCriado && w.brasao == esperado,
                          "o brasão montado no editor foi salvo: " + textoBrasao(ctx_.dados.castelo, w.brasao));
                verificar(w.marcos.contains("brasao"), "o brasão novo vira página nas Crônicas");
                w.jogador.pos = {31.0f * 16, 19.0f * 16};  // a praça, entre os estandartes
                w.jogador.dir = Direcao::Baixo;
            }
            if (quadro_ == 100) capturar("86_estandartes");
            if (quadro_ == 102) w.jogador.pos = {32.0f * 16, 10.0f * 16};
            if (quadro_ == 118) capturar("87_bandeiras_castelo");
            if (quadro_ == 120) proxima();
            return;
        }
        // ---------- Fase 17: a pilha de painéis e as mensagens ----------
        case 54: {  // N abre o histórico; o relógio para com qualquer painel e volta a andar quando a pilha esvazia
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) w.relogio.minutos = 11 * 60;
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_N);
            if (quadro_ == 14) {
                verificar(cena.aberto(Painel::Mensagens) && w.relogio.parado, "N abre as mensagens e o relógio para");
                capturar("88_mensagens");
            }
            if (quadro_ == 18) in.simularToque(SDL_SCANCODE_N);
            if (quadro_ == 26) verificar(cena.pilha().empty() && !w.relogio.parado, "N fecha as mensagens e o relógio volta a andar");
            if (quadro_ == 30) in.simularToque(SDL_SCANCODE_G);
            if (quadro_ == 38) verificar(cena.pilha().size() == 1 && cena.aberto(Painel::Conselho), "o conselho é o único painel na pilha");
            if (quadro_ == 40) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 48) {
                verificar(cena.pilha().empty(), "Esc esvazia a pilha");
                proxima();
            }
            return;
        }
        // ---------- Fase 18: o povo com nome e o clima ----------
        case 55: {  // um dia de chuva com o vilarejo cheio: medir o quadro, conversar com um aldeão, a lista do povo e a neve
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                w.inventario.definir("comida", 400);
                w.estado.populacaoBase += 40;  // casas a mais só para medir o vilarejo cheio
                w.estado.populacao = std::min(45, w.resumo().populacaoMax);
                w.estado.felicidade = 75.0f;
                w.dormir(false);
                while (w.tempoDoDia(w.relogio.dia).id != "chuva") ++w.relogio.dia;
                w.relogio.minutos = 10 * 60;
                w.jogador.pos = {31.0f * 16, 21.0f * 16};
                abatesAntes_ = 0;
            }
            if (quadro_ == 8) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 30) {
                int ruas = 0;
                for (auto [e, a] : w.reg.view<const Aldeao>().each()) ruas += w.habitante(a.habitante) != nullptr;
                verificar(static_cast<int>(w.povo.size()) == w.estado.populacao - w.moradoresComNome() && ruas == std::min(16, static_cast<int>(w.povo.size())),
                          std::format("{} pessoas com nome; {} andando pela vila, cada uma com a sua ficha", w.povo.size(), ruas));
                verificar(w.tempoAqui().id == "chuva", "hoje chove (a horta foi regada pela chuva)");
                capturar("89_chuva");
            }
            if (quadro_ == 640) {  // 600 quadros de chuva com o vilarejo cheio
                // 1.29.1: a meta de 100 vale para o jogo otimizado (o que vai no pacote); em Debug o número só fica anotado
                const std::string medida = std::format("{:.0f} quadros por segundo com {} pessoas e chuva", ctx_.app.fps(), w.estado.populacao);
                // 1.38: fora da tela (roteiro.ps1 -Fora) os quadros vêm limitados a uns 33 por segundo, e a meta também não vale
#ifdef NDEBUG
                if (SDL_getenv("KOA_JANELA_FORA")) relatorio_.push_back("medida (janela fora da tela, sem meta): " + medida);
                else verificar(ctx_.app.fps() >= 100.0, medida);
#else
                relatorio_.push_back("medida (Debug, sem meta): " + medida);
#endif                // Uma aldeã num lugar livre, parada para conversar
                if (auto vista = w.reg.view<Posicao, Aldeao>(); vista.begin() != vista.end()) {
                    entt::entity e = *vista.begin();
                    for (const entt::entity o : vista)
                        if (vista.get<Aldeao>(o).variante >= 4) e = o;
                    int certas = 0, mulheres = 0, lugar = 0;
                    for (auto [o, a] : w.reg.view<const Aldeao>().each())
                        if (const Habitante* h = w.habitante(a.habitante)) {
                            const bool mulher = ctx_.dados.povo.femininos.contains(h->nome);
                            certas += (a.variante >= 4) == mulher;
                            mulheres += mulher;
                        }
                    verificar(mulheres > 0 && certas == std::min(16, static_cast<int>(w.povo.size())),
                              std::format("a figura segue o nome: {} mulheres entre {} na rua", mulheres, certas));
                    for (const entt::entity o : vista) {  // os outros em fila, para a foto
                        if (o == e || lugar >= 10) continue;
                        vista.get<Posicao>(o).v = {30.0f * 16 + 8 + (lugar / 2 + 1) * (lugar % 2 ? 24.0f : -24.0f), 25.0f * 16};
                        vista.get<Aldeao>(o).espera = 99.0f;
                        if (auto* mv = w.reg.try_get<Movimento>(o)) mv->caminho.clear();
                        ++lugar;
                    }
                    Posicao& p = vista.get<Posicao>(e);
                    p.v = {30.0f * 16 + 8, 25.0f * 16};
                    vista.get<Aldeao>(e).espera = 99.0f;
                    if (auto* mv = w.reg.try_get<Movimento>(e)) mv->caminho.clear();
                    w.jogador.pos = p.v + glm::vec2(0, 8);
                    w.jogador.dir = Direcao::Cima;
                }
            }
            if (quadro_ == 645) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 660) {
                verificar(cena.aberto(Painel::Ficha), "E perto de uma aldeã abre a ficha dela");
                capturar("90_ficha");
            }
            if (quadro_ == 662) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 664)  // a Irmã Maelis entra na foto
                if (const entt::entity m = w.morador("maelis"); m != entt::null) {
                    w.reg.get<Posicao>(m).v = {30.0f * 16 + 8, 23.0f * 16};
                    w.reg.get<Movimento>(m).caminho.clear();
                }
            if (quadro_ == 668) capturar("90b_povo_na_rua");
            if (quadro_ == 670) in.simularToque(SDL_SCANCODE_P);
            if (quadro_ == 680) {
                verificar(cena.aberto(Painel::Povo), "P abre a lista do povo");
                capturar("91_povo");
            }
            if (quadro_ == 682) in.simularClique(ke::BotaoMouse::Esquerdo, {200, 64 + 14 * 2});  // a terceira pessoa
            if (quadro_ == 692) verificar(cena.aberto(Painel::Ficha), "o clique na lista abre a ficha");
            if (quadro_ == 694) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 698) in.simularToque(SDL_SCANCODE_P);
            if (quadro_ == 706) {
                verificar(cena.pilha().empty(), "Esc e P fecham a ficha e a lista");
                while (w.tempoDoDia(w.relogio.dia).id != "neve") ++w.relogio.dia;
                w.jogador.pos = {31.0f * 16, 21.0f * 16};
            }
            if (quadro_ == 740) {
                verificar(w.tempoAqui().id == "neve", "um dia de neve no inverno");
                capturar("92_neve");
            }
            if (quadro_ == 742) proxima();
            return;
        }
        // ---------- Fase 19: os vizinhos, a reputação e a intriga ----------
        case 56: {  // T abre os vizinhos: S e E assinam a Rota da Pedra, o clique na Ordem troca de povo e outro aceita a missão dela; a fama aparece nas barras
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                w.inventario.definir("ouro", 300);
                w.mudarRelacao("anoes", 25.0f - w.relacaoCom("anoes"));
                for (const char* m : {"decisao:refugiados:acolher", "decisao:panelaco:baixar"}) w.marcar(m, "", true);
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_T);
            if (quadro_ == 14) {
                verificar(cena.aberto(Painel::Vizinhos) && w.relogio.parado, "T abre os vizinhos e o relógio para");
                capturar("93_vizinhos");
            }
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_S);  // a primeira linha é o presente; a segunda, a Rota da Pedra
            if (quadro_ == 18) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 24) {
                const int ouro = w.inventario.quantidade("ouro");
                verificar(w.tratados.contains("rota_pedra") && ouro == 260, std::format("E assina a Rota da Pedra (ouro {})", ouro));
            }
            if (quadro_ == 26) in.simularClique(ke::BotaoMouse::Esquerdo, {120, 130});  // a Ordem, na lista de povos
            if (quadro_ == 30) in.simularClique(ke::BotaoMouse::Esquerdo, {400, 224});  // a primeira missão dela
            if (quadro_ == 36) {
                verificar(w.missoes.contains("floresta_doente"), "o clique aceita a missão da Ordem Arcana");
                capturar("94_vizinhos_tratado");
            }
            if (quadro_ == 38) in.simularToque(SDL_SCANCODE_T);
            if (quadro_ == 46) {
                verificar(cena.pilha().empty(), "T fecha os vizinhos");
                verificar(w.reputacao.justica >= 12.0f, std::format("as decisões justas pesam na fama (justiça {:+.0f})", w.reputacao.justica));
            }
            if (quadro_ == 60) proxima();
            return;
        }
        // ---------- Fase 20: o mercado vivo, o Livro do Reino e a acessibilidade ----------
        case 57: {  // V abre o mercado (aba do Livro); compra e venda; o clique e o Tab trocam de aba; o botão do Livro
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 600);
                verificar(!w.construir("mercado", lugarLivre(w, "mercado", {44, 26})).empty(), "o mercado começa a subir");
                w.dormir(false);
                w.relogio.minutos = 10 * 60;
                w.jogador.pos = {31.0f * 16, 21.0f * 16};
            }
            if (quadro_ == 8) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 20) in.simularToque(SDL_SCANCODE_V);
            if (quadro_ == 30) {
                verificar(cena.aberto(Painel::Mercado) && w.nivelMercado() > 0, "V abre o mercado, que já está de pé");
                capturar("95_mercado");
                ouroAntes_ = w.inventario.quantidade("ouro");
                abatesAntes_ = w.inventario.quantidade("comida");  // reaproveitado: a comida antes da compra
            }
            if (quadro_ == 32) in.simularToque(SDL_SCANCODE_E);  // a primeira linha: comida
            if (quadro_ == 40) {
                verificar(w.inventario.quantidade("comida") == abatesAntes_ + 10 && w.inventario.quantidade("ouro") < ouroAntes_, "E compra um lote de comida");
                ouroAntes_ = w.inventario.quantidade("ouro");
            }
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_Q);
            if (quadro_ == 50) {
                verificar(w.inventario.quantidade("comida") == abatesAntes_ && w.inventario.quantidade("ouro") > ouroAntes_ && w.mercado.negociadosHoje == 2,
                          "Q vende o lote de volta (a taxa fica com o mercado)");
            }
            if (quadro_ == 52) in.simularClique(ke::BotaoMouse::Esquerdo, {288, 352});  // a aba Povo (a 5ª de 10), na faixa do Livro
            if (quadro_ == 62) verificar(cena.aberto(Painel::Povo) && !cena.aberto(Painel::Mercado), "o clique na aba troca o painel");
            if (quadro_ == 64) in.simularToque(SDL_SCANCODE_TAB);
            if (quadro_ == 74) {
                verificar(cena.aberto(Painel::Vizinhos) && cena.pilha().size() == 1, "Tab passa para a próxima aba");
                capturar("96_livro_abas");
            }
            if (quadro_ == 76) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 84) verificar(cena.pilha().empty(), "Esc fecha o Livro");
            if (quadro_ == 86) in.simularClique(ke::BotaoMouse::Esquerdo, {512, 343});  // o botão do Livro, na barra de teclas
            if (quadro_ == 96) verificar(cena.aberto(Painel::Vizinhos), "o botão abre o Livro na última aba");
            if (quadro_ == 98) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 106) {
                // Texto grande: avisos e dicas em dobro; o mouse em cima do ouro mostra a dica
                ctx_.opcoes.textoGrande = true;
                cena.avisar("Texto grande: os avisos e as dicas ficam com a letra em dobro.");
                in.simularMouse({148, 16});
            }
            if (quadro_ == 116) capturar("97_texto_grande");
            if (quadro_ == 118) {
                ctx_.opcoes.textoGrande = false;
                in.simularMouse({-1, -1});  // o mouse sai de cima do ouro (a dica some)
                in.simularToque(SDL_SCANCODE_ESCAPE);  // menu de pausa
            }
            if (quadro_ == 122 || quadro_ == 124 || quadro_ == 126) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 128) in.simularToque(SDL_SCANCODE_E);  // Controles
            if (quadro_ == 136) in.simularToque(SDL_SCANCODE_E);  // trocar a tecla de "andar para cima"
            if (quadro_ == 140) in.simularToque(SDL_SCANCODE_I);
            if (quadro_ == 146) {
                verificar(ctx_.opcoes.teclas.contains("cima") && ctx_.opcoes.teclas.at("cima") == "I" && ctx_.app.input().tecla("cima") == SDL_SCANCODE_I,
                          "a tecla de andar para cima virou I (e foi para o config.json)");
                capturar("98_controles");
            }
            if (quadro_ == 148 || quadro_ == 150) in.simularToque(SDL_SCANCODE_W);  // "Restaurar o padrão"
            if (quadro_ == 152) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 158) verificar(ctx_.opcoes.teclas.empty() && ctx_.app.input().tecla("cima") == SDL_SCANCODE_W, "Restaurar volta o W");
            if (quadro_ == 160 || quadro_ == 166) in.simularToque(SDL_SCANCODE_ESCAPE);  // fecha os controles e o menu
            if (quadro_ == 176) {
                verificar(cena.pilha().empty(), "Esc volta das opções e do menu");
                proxima();
            }
            return;
        }
        // ---------- Fase 21: a linhagem ----------
        case 58: {  // Y abre a família: casar com a Edda; o filho nasce, cresce com o tutor; a coroa passa (com confirmação)
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            auto noites = [&](int n) {
                for (int i = 0; i < n; ++i) w.dormir(false);
                w.relogio.minutos = 10 * 60;
            };
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 800);
                for (auto [e, m, rel] : w.reg.view<const Morador, Relacionamento>().each())
                    if (m.id == "edda") rel.afinidade = 820;
                diaAntes_ = w.herdeiro().id;
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_Y);
            if (quadro_ == 14) {
                verificar(cena.aberto(Painel::Familia), "Y abre a família");
                capturar("99_familia");
            }
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_S);  // a segunda linha: a Edda
            if (quadro_ == 18) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 26) {
                const Membro* c = w.linhagem.membro(w.herdeiro().conjuge);
                verificar(c && c->npc == "edda", "E casa o herdeiro com a Edda");
            }
            if (quadro_ == 28) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 34) {
                w.marcar("conselho_formado", "", true);
                w.nomear("tesoureiro", "bram");
                w.lealdade["bram"] = 85;
                noites(7);
                const auto filhos = w.linhagem.filhosDe(w.herdeiro().id);
                verificar(filhos.size() == 1, "o primeiro filho nasce 7 dias depois do casamento");
                if (!filhos.empty()) w.definirTutor(filhos[0]->id, "tesoureiro");
                noites(28);
            }
            if (quadro_ == 40) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 50) in.simularToque(SDL_SCANCODE_Y);
            if (quadro_ == 60) {
                const auto filhos = w.linhagem.filhosDe(w.herdeiro().id);
                verificar(!filhos.empty() && filhos[0]->adulto && filhos[0]->tracos.size() == 2 && filhos[0]->tracos[1] == "astuto",
                          std::format("o filho cresceu com o Mestre da Moeda: {}", filhos.empty() ? "" : textoTracos(ctx_.dados.linhagem, filhos[0]->tracos)));
                capturar("100_familia_herdeiro");
            }
            if (quadro_ == 62) in.simularToque(SDL_SCANCODE_E);  // passar a coroa: pede confirmação
            if (quadro_ == 66) verificar(cena.aberto(Painel::Familia) && w.linhagem.reinado == 1, "o primeiro E só pede confirmação");
            if (quadro_ == 68) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 80) {
                verificar(w.linhagem.reinado == 2 && w.herdeiro().id != diaAntes_ && w.reino.construcao("casa_herdeiro") != nullptr,
                          std::format("a coroa passou para {} (ano {} do reino) e o reino continua", w.herdeiro().nome, w.anoDoReino()));
                capturar("101_sucessao");
            }
            if (quadro_ == 84) in.simularToque(SDL_SCANCODE_C);
            if (quadro_ == 88) in.simularToque(SDL_SCANCODE_A);  // a etapa 25 deixou os fragmentos abertos: volta às páginas
            if (quadro_ == 94) {
                verificar(cena.aberto(Painel::Cronicas) && !w.cronicas.empty() && w.cronicas.back().reinado == 2, "as Crônicas abrem o segundo reinado");
                capturar("102_cronicas_reinados");
            }
            if (quadro_ == 96) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 104) verificar(cena.pilha().empty(), "Esc fecha as Crônicas");
            // 1.31: com os painéis fechados aparece o cartão da coroa; quem reina com nome de mulher tem figura própria
            if (quadro_ == 150) {
                verificar(cena.cartao() == "coroacao", "o cartão da sucessão aparece no canto");
                capturar("102b_cartao_coroacao");
            }
            if (quadro_ == 152) {
                nomeAntes_ = w.herdeiro().nome;
                w.linhagem.membro(w.linhagem.atual)->nome = "Petra";
                in.simularToque(SDL_SCANCODE_Y);
            }
            if (quadro_ == 162) {
                verificar(w.herdeira(), "Petra é a herdeira");
                verificar(w.nomeTitulo() == w.titulo().nomeF, "o título fica no feminino: " + w.nomeTitulo());
                capturar("102c_familia_herdeira");
            }
            if (quadro_ == 164) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 174) cena.abrirForja();
            if (quadro_ == 182) {
                verificar(cena.forjaAberta(), "a forja abre");
                capturar("102e_forja");
            }
            if (quadro_ == 184) in.simularToque(SDL_SCANCODE_ESCAPE);
            // 1.31.1: as páginas e o povo no feminino (as telas abertas com ela no trono)
            if (quadro_ == 190) in.simularToque(SDL_SCANCODE_C);
            if (quadro_ == 200) capturar("102f_cronicas_herdeira");
            if (quadro_ == 202) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 210) in.simularToque(SDL_SCANCODE_P);
            if (quadro_ == 220) {
                verificar(cena.aberto(Painel::Povo), "P abre o povo com a herdeira");
                capturar("102g_povo_feminino");
            }
            if (quadro_ == 222) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 560) capturar("102d_herdeira_no_mundo");  // o título e o cartão já saíram da frente
            if (quadro_ == 562) {
                w.linhagem.membro(w.linhagem.atual)->nome = nomeAntes_;
                proxima();
            }
            return;
        }
        // ---------- Mundo vivo (1.14) ----------
        case 59: {  // uma aldeia com fome: a notícia chega de manhã (no máximo 2) e R permite ajudar
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                w.inventario.definir("comida", 300);
                w.marcar("missao:limpar_estrada", "", true);
                w.mundoVivo.aldeias.at("vau_cinzento").prosperidade = 22.0f;
                w.mundoVivo.aldeias.at("vau_cinzento").sumiu = false;
                w.mundoVivo.aldeias.at("vau_cinzento").povo = 30;  // as etapas anteriores deixaram as terras sem cuidado: o Vau já tinha se esvaziado
                w.mundoVivo.pedidos.clear();
                int noites = 0;
                while (std::ranges::none_of(w.mundoVivo.pedidos, [](const PedidoAberto& p) { return p.aldeia == "vau_cinzento"; }) && noites < 10) {
                    w.mundoVivo.aldeias.at("vau_cinzento").prosperidade = 22.0f;
                    w.mundoVivo.aldeias.at("vau_cinzento").povo = 30;
                    w.dormir(false);
                    ++noites;
                }
                const auto n = std::ranges::count_if(w.ultimoRelatorio.notas, [](const std::string& s) { return s.starts_with("Notícia: "); });
                verificar(n >= 1 && n <= 2, std::format("{} notícia(s) no relatório da manhã (de {} da noite)", n, w.mundoVivo.noticias.size()));
                w.inventario.definir("comida", 300);  // as noites de espera comeram a comida
                // O pedido do Vau na primeira linha do painel
                std::ranges::stable_partition(w.mundoVivo.pedidos, [](const PedidoAberto& p) { return p.aldeia == "vau_cinzento"; });
                w.relogio.minutos = 10 * 60;
            }
            if (quadro_ == 8) capturar("103_noticias_manha");
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            if (quadro_ == 20) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 30) {
                verificar(cena.aberto(Painel::Regioes) && !w.mundoVivo.pedidos.empty(), "R abre as Terras com o pedido do Vau Cinzento");
                capturar("104_terras_aldeias");
            }
            if (quadro_ == 32) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 40) {
                verificar(w.mundoVivo.aldeias.at("vau_cinzento").gratidao == 1, "E atende: Valdren ajudou o Vau Cinzento");
                in.simularToque(SDL_SCANCODE_ESCAPE);
            }
            if (quadro_ == 48) {
                verificar(cena.pilha().empty(), "Esc fecha as Terras");
                proxima();
            }
            return;
        }
        // ---------- Guarda Real (1.15) ----------
        case 60: {  // U abre a Guarda: forma lanceiros, manda guardar a floresta; de manhã o soldo foi cobrado
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 900);
                if (!w.guardaDisponivel() && !w.erguerAla("quartel")) w.alas.push_back("quartel");  // atalho do roteiro: o castelo já tem as alas da fase 16
                w.esquadras.clear();
                w.visitadas.insert("floresta");
                in.simularMouse({-1, -1});
            }
            if (quadro_ == 5) in.simularToque(SDL_SCANCODE_U);
            if (quadro_ == 14) {
                verificar(cena.aberto(Painel::Guarda) && w.guardaDisponivel(), "U abre a Guarda Real (o Quartel está erguido)");
                capturar("105_guarda");
            }
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_E);  // a primeira linha: formar lanceiros
            if (quadro_ == 22) verificar(w.esquadras.size() == 1 && w.esquadras[0].tipo == "lanceiros", "E forma uma esquadra de lanceiros");
            if (quadro_ == 24 || quadro_ == 28) in.simularToque(SDL_SCANCODE_E);  // posto: reserva → escolta → floresta
            if (quadro_ == 36) {
                verificar(!w.esquadras.empty() && w.esquadras[0].posto == "regiao:floresta",
                          std::format("a esquadra foi guardar a floresta ({})", w.esquadras.empty() ? "" : w.nomePosto(w.esquadras[0].posto)));
                capturar("106_guarda_esquadra");
            }
            if (quadro_ == 38) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 44) {
                const float antes = w.estadoRegioes.at("floresta").corrupcao;
                w.dormir(false);
                w.relogio.minutos = 10 * 60;
                const bool soldo = std::ranges::any_of(w.ultimoRelatorio.variacoes, [](const auto& v) { return v.first == "ouro|soldo da guarda"; });
                verificar(soldo && w.estadoRegioes.at("floresta").corrupcao < antes + 2.0f,
                          std::format("de manhã, soldo cobrado e a floresta guardada ({:.0f} → {:.0f})", antes, w.estadoRegioes.at("floresta").corrupcao));
            }
            if (quadro_ == 50) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
            // 1.34: as ordens pelo mapa das Terras: três esquadras, um pedido de socorro e uma caravana na estrada
            if (quadro_ == 58) {
                for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 900);
                w.formarEsquadra("arqueiros");
                w.formarEsquadra("lanceiros");
                for (auto& [id, a] : w.mundoVivo.aldeias) a.sumiu = false, a.povo = 30, a.prosperidade = 60.0f, a.proximaCaravana = w.relogio.dia + (id == "ermo_velas" ? 2 : 4);
                w.mundoVivo.pedidos = {{"bandidos", "vau_cinzento", w.relogio.dia + 2}};
                w.visitadas.insert("minas");
                w.marcar("missao:limpar_estrada", "", true);
                xInicial_ = w.estadoRegioes.at("floresta").corrupcao;  // volta antes da noite: a próxima etapa quer a floresta cheia
                w.estadoRegioes.at("floresta").corrupcao = 45.0f;
            }
            if (quadro_ == 62) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 70) {
                verificar(cena.painelRegioesAberto() && cena.lugarNoMapa() == "aldeia:vau_cinzento", "o mapa das Terras abre em quem pediu socorro (1.34)");
                capturar("107a_mapa_socorro");
            }
            // As ordens do Vau: o pedido, depois proteger e escoltar com cada esquadra. A segunda esquadra protege
            if (quadro_ >= 72 && quadro_ < 78 && quadro_ % 2 == 0) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 80) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 84) verificar(w.esquadras.size() == 3 && w.esquadras[1].posto == "aldeia:vau_cinzento", "pelo mapa, a segunda esquadra foi proteger o Vau Cinzento");
            // D anda pelo mapa até Pedra Alta; a última ordem é a terceira esquadra escoltar a caravana
            if (quadro_ >= 86 && quadro_ < 110 && quadro_ % 4 == 2 && cena.lugarNoMapa() != "aldeia:pedra_alta") in.simularToque(SDL_SCANCODE_D);
            if (quadro_ == 112) in.simularToque(SDL_SCANCODE_W);
            if (quadro_ == 114) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 120) {
                verificar(w.esquadras.size() == 3 && w.esquadras[2].posto == "escolta:pedra_alta", "a terceira escolta a caravana de Pedra Alta");
                capturar("107b_mapa_escolta");
            }
            if (quadro_ == 121) in.simularClique(ke::BotaoMouse::Esquerdo, {170, 84});  // clique nas casas do Vau Cinzento
            if (quadro_ == 124) {
                verificar(cena.lugarNoMapa() == "aldeia:vau_cinzento", "o clique escolhe o lugar no mapa");
                in.simularMouse({-1, -1});
                in.simularToque(SDL_SCANCODE_ESCAPE);
            }
            if (quadro_ == 128) {
                w.estadoRegioes.at("floresta").corrupcao = xInicial_;
                w.esquadras[1].nivel = 3;  // treinada: vence mesmo com a terra tomada
                w.dormir(false);
                w.relogio.minutos = 10 * 60;
                verificar(std::ranges::none_of(w.mundoVivo.pedidos, [&](const PedidoAberto& p) { return p.aldeia == "vau_cinzento" && p.def == "bandidos"; }),
                          "de manhã, a Guarda livrou o Vau dos bandidos, sem ouro");
            }
            if (quadro_ == 134) capturar("107c_manha_da_guarda");
            if (quadro_ == 136) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 144) {
                w.esquadras.clear();
                proxima();
            }
            return;
        }
        // ---------- Combate com escolhas (1.16) ----------
        case 61: {  // na floresta: o arqueiro atira de longe, Shift esquiva, J segurado carrega o golpe
            if (quadro_ == 1) {
                w.entrarRegiao("floresta", {10, 10}, Direcao::Baixo);
                w.jogador.vida = w.jogador.vidaMax;
                for (auto [e, p, i] : w.reg.view<Posicao, Inimigo>().each())
                    if (i.tipo == "arqueiro_espectral") {
                        w.jogador.pos = p.v + glm::vec2(100, 0);
                        break;
                    }
                w.jogador.dir = Direcao::Esquerda;
                in.simularMouse({-1, -1});
            }
            if (quadro_ == 150) {
                verificar(!w.reg.view<Projetil>().empty() || w.jogador.vida < w.jogador.vidaMax, "o Arqueiro Espectral atira de longe");
                capturar("107_combate_distancia");
                in.simularToque(SDL_SCANCODE_LSHIFT);
            }
            if (quadro_ == 152) verificar(w.jogador.esquiva > 0.0f, "Shift esquiva");
            // 1.19: segurando o botão do mouse, a espada carrega e o golpe forte sai sozinho quando a carga enche
            if (quadro_ == 200) in.simularMouse({120, 180}), in.simularSegurarMouse(ke::BotaoMouse::Esquerdo, true);
            if (quadro_ == 226) {
                verificar(w.jogador.carga > 0.2f, "segurar o botão do mouse carrega o golpe");
                capturar("108_golpe_carregando");
            }
            if (quadro_ == 241) verificar(w.jogador.carregado && w.jogador.acao > 0.0f, "com a carga cheia, o golpe forte sai sem soltar o mouse");
            if (quadro_ == 242) in.simularSegurarMouse(ke::BotaoMouse::Esquerdo, false);
            // 1.32: no pátio das ruínas, ao meio-dia, uma criatura de cada jeito cai e some
            if (quadro_ == 330) {
                w.relogio.minutos = 12 * 60;
                w.jogador.pos = {23 * 16 + 8, 11 * 16 + 12};
                w.jogador.dir = Direcao::Cima;
                w.jogador.invulneravel = 99.0f;
                std::set<std::string> postos;
                for (auto [e, p, i] : w.reg.view<Posicao, Inimigo>().each())
                    if (postos.size() < 4 && postos.insert(i.tipo).second) {
                        p.v = {(20 + 3 * postos.size()) * 16.0f, 14 * 16.0f + 10};
                        i.vida = 1;
                        i.recarga = i.recargaTiro = 99.0f;
                    }
                verificar(postos.size() == 4, "quatro tipos de criatura na floresta");
            }
            if (quadro_ == 336) capturar("108b_queda_antes");
            if (quadro_ == 338)
                for (auto [e, i] : w.reg.view<Inimigo>().each())
                    if (i.vida == 1) i.queimando = 1.0f, i.tickQueima = 0.0f;
            if (quadro_ == 342) verificar(w.reg.view<Caindo>().size() == 4, "as quatro criaturas tombam antes de sumir");
            if (quadro_ == 350) capturar("108c_queda_meio");
            if (quadro_ == 364) capturar("108d_queda_fim");
            if (quadro_ == 410) {
                verificar(w.reg.view<Caindo>().empty(), "os corpos somem depois da queda");
                w.jogador.invulneravel = 0.0f;
                w.entrarRegiao("vilarejo", {31, 21}, Direcao::Baixo);
                w.jogador.vida = w.jogador.vidaMax;
                proxima();
            }
            return;
        }
        // ---------- Segundo e terceiro atos (1.17) ----------
        case 62: {  // com o primeiro ato, a floresta leva ao Pântano das Cinzas; com o segundo, o pântano leva à Torre do Selo
            auto atravessar = [&](const std::string& destino) {
                for (const auto& s : w.infoAtual().saidas)
                    if (s.destino == destino) w.jogador.pos = {s.tile.x * 16 + 8.0f, s.tile.y * 16 + 12.0f};
            };
            if (quadro_ == 1) {
                for (const PistaDef& p : ctx_.dados.lore.pistas)
                    if (p.ato == 1) w.marcar("pista:" + p.id, p.titulo, true);
                w.entrarRegiao("floresta", {10, 10}, Direcao::Baixo);
                w.jogador.vida = w.jogador.vidaMax;
                w.relogio.minutos = 11 * 60;
                atravessar("pantano");
            }
            if (quadro_ == 60) {
                verificar(w.regiaoAtual == "pantano", "com o primeiro ato, a floresta leva ao Pântano das Cinzas");
                verificar(w.estiloVisual() == "pantano", "o pântano usa a arte própria (1.20)");
                w.jogador.pos = {20 * 16.0f, 12 * 16.0f};
                w.jogador.invulneravel = 99.0f;
            }
            if (quadro_ == 100) capturar("109_pantano");
            if (quadro_ == 102) {
                for (const PistaDef& p : ctx_.dados.lore.pistas)
                    if (p.ato == 2) w.marcar("pista:" + p.id, p.titulo, true);
                w.escolher("sacerdotisa", "interrogar");
                verificar(w.marcos.contains("misterio:segundo_ato"), "os fragmentos e a escolha diante da Sacerdotisa fecham o segundo ato");
                atravessar("torre");
            }
            if (quadro_ == 160) {
                verificar(w.regiaoAtual == "torre", "com o segundo ato, o pântano leva à Torre do Selo");
                verificar(w.estiloVisual() == "selo", "a Torre do Selo usa a arte própria (1.20)");
                w.jogador.pos = {14 * 16.0f + 8, 12 * 16.0f};
            }
            if (quadro_ == 200) capturar("110_torre_selo");
            // 1.19: colado em Varek, ele para, brilha e marca o círculo no chão antes do golpe em área
            if (quadro_ == 202)
                for (auto [e, p, i] : w.reg.view<Posicao, Inimigo>().each())
                    if (i.tipo == "varek") {
                        w.jogador.pos = p.v + glm::vec2(26, 0);
                        w.jogador.invulneravel = 99.0f;
                        i.perseguindo = true;
                        i.recargaGolpe = 0.0f;
                    }
            if (quadro_ == 220) {
                bool preparando = false;
                for (auto [e, i] : w.reg.view<const Inimigo>().each()) preparando |= i.tipo == "varek" && i.preparo > 0.0f;
                verificar(preparando, "Varek avisa o golpe em área (para e marca o chão)");
                capturar("113_chefe_golpe_area");
            }
            if (quadro_ > 220 && quadro_ < 400) {  // 1.32: o golpe cai e o chefe desaba junto
                for (auto [e, i] : w.reg.view<const Inimigo>().each())
                    if (i.tipo == "varek" && i.pancada && i.ataque > 0.0f && i.ataque < Inimigo::DURACAO_ATAQUE * 0.85f) {
                        verificar(true, "o golpe em área de Varek tem gesto próprio");
                        capturar("113b_chefe_pancada");
                        quadro_ = 400;
                        break;
                    }
                if (quadro_ == 399) verificar(false, "o golpe em área de Varek tem gesto próprio");
            }
            // 1.33: os quatro chefes lado a lado em cada quadro próprio
            const char* chefes[] = {"cavaleiro_caido", "varek", "golem_cinzas", "sacerdotisa_cinzas"};
            if (quadro_ == 560) {
                std::vector<entt::entity> sai;
                for (auto [e, i] : w.reg.view<Inimigo>().each()) sai.push_back(e);
                w.reg.destroy(sai.begin(), sai.end());
                w.jogador.pos = {14 * 16.0f + 8, 15 * 16.0f};
                w.jogador.dir = Direcao::Cima;
                for (int n = 0; n < 4; ++n) {
                    const auto e = w.reg.create();
                    w.reg.emplace<Posicao>(e, glm::vec2((8 + 4 * n) * 16.0f + 8, 13 * 16.0f));
                    Inimigo& i = w.reg.emplace<Inimigo>(e);
                    i.tipo = chefes[n];
                    i.origem = i.destino = w.reg.get<Posicao>(e).v;
                    i.vida = i.vidaMax = 100;
                    i.rendido = true;
                }
            }
            if (quadro_ == 610) capturar("113e_chefes_joelhos");
            if (quadro_ == 612 || quadro_ == 616)
                for (auto [e, i] : w.reg.view<Inimigo>().each()) {
                    i.rendido = quadro_ == 616;  // na 616, parados para a câmera
                    i.perseguindo = true;
                    i.recarga = i.recargaTiro = i.recargaInvestida = i.recargaGolpe = 99.0f;
                    if (quadro_ == 612) i.preparo = 0.3f;
                }
            if (quadro_ == 614) capturar("113c_chefes_arma");
            if (quadro_ == 618)
                for (auto [e, i] : w.reg.view<Inimigo>().each()) i.rendido = false, i.preparo = 0.0f, i.atacar({0.0f, 1.0f}, true);
            if (quadro_ == 620) capturar("113d_chefes_golpe");
            if (quadro_ == 622) {
                std::vector<std::pair<std::string, glm::vec2>> caem;
                std::vector<entt::entity> sai;
                for (auto [e, p, i] : w.reg.view<const Posicao, const Inimigo>().each()) caem.push_back({i.tipo, p.v}), sai.push_back(e);
                w.reg.destroy(sai.begin(), sai.end());
                for (const auto& [tipo, onde] : caem) {
                    const auto c = w.reg.create();
                    w.reg.emplace<Posicao>(c, onde);
                    w.reg.emplace<Caindo>(c, Caindo{tipo, Direcao::Baixo, {0.0f, 0.0f}, 1.2f, 2.4f});
                }
                verificar(caem.size() == 4, "os quatro chefes têm quadros de ataque e de queda (1.33)");
            }
            if (quadro_ == 626) capturar("113f_chefes_caidos");
            // 1.35: as dez criaturas comuns em cada quadro próprio, no campo do vilarejo, ao meio-dia (na Torre é escuro demais)
            if (quadro_ == 630) {
                w.entrarRegiao("vilarejo", {31, 28}, Direcao::Cima);
                while (w.tempoDoDia(w.relogio.dia).id != "limpo") ++w.relogio.dia;
                w.relogio.minutos = 12 * 60;
                w.jogador.invulneravel = 99.0f;
            }
            if (quadro_ == 931) {  // depois do letreiro do lugar
                const char* comuns[] = {"lobo", "matilha", "esqueleto", "conjurador_ossos", "ossada", "aranha", "cuspidora", "enxame", "sombra", "arqueiro_espectral"};
                for (int n = 0; n < 10; ++n) {
                    const auto e = w.reg.create();
                    w.reg.emplace<Posicao>(e, glm::vec2((25 + 3 * (n % 5)) * 16.0f + 8, (n < 5 ? 24.0f : 26.0f) * 16.0f));
                    Inimigo& i = w.reg.emplace<Inimigo>(e);
                    i.tipo = comuns[n];
                    i.origem = i.destino = w.reg.get<Posicao>(e).v;
                    i.vida = i.vidaMax = 100;
                }
            }
            if (quadro_ >= 930 && quadro_ < 946) {
                for (auto [e, i] : w.reg.view<Inimigo>().each()) {
                    i.espera = 9.0f, i.recarga = i.recargaTiro = 99.0f;
                    if (quadro_ == 932 || quadro_ == 936) i.atacar({w.jogador.pos.x < w.reg.get<Posicao>(e).v.x ? -1.0f : 1.0f, 0.0f}), i.ataque *= quadro_ == 932 ? 0.98f : 0.7f;
                    if (quadro_ == 940) i.ataque = 0.0f, i.dor = Inimigo::DURACAO_DOR;
                }
                if (quadro_ == 934) capturar("113g_criaturas_arma");
                if (quadro_ == 938) capturar("113h_criaturas_golpe");
                if (quadro_ == 942) capturar("113i_criaturas_abalo");
            }
            if (quadro_ == 946) {
                std::vector<std::tuple<std::string, glm::vec2, Direcao>> caem;
                std::vector<entt::entity> sai;
                for (auto [e, p, i] : w.reg.view<const Posicao, const Inimigo>().each()) caem.emplace_back(i.tipo, p.v, i.dir), sai.push_back(e);
                w.reg.destroy(sai.begin(), sai.end());
                for (const auto& [tipo, onde, dir] : caem) {
                    const auto c = w.reg.create();
                    w.reg.emplace<Posicao>(c, onde);
                    w.reg.emplace<Caindo>(c, Caindo{tipo, dir, {0.0f, 0.0f}, 0.3f, 1.0f});
                }
                verificar(caem.size() == 10, "as dez criaturas comuns têm quadros de ataque e de queda (1.35)");
            }
            if (quadro_ == 950) capturar("113j_criaturas_caidas");
            if (quadro_ == 970) {
                w.jogador.invulneravel = 0.0f;
                w.entrarRegiao("vilarejo", {31, 21}, Direcao::Baixo);
                proxima();
            }
            return;
        }
        // ---------- A Quinta Era, Coroa Eterna (1.18) ----------
        case 63: {  // o final da Queda (aprisionar) com a Alta Fantasia: na noite seguinte, a Coroa Eterna e o epílogo
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                for (int e = 1; e <= 3; ++e) w.marcar("era:" + std::to_string(e), "", true);
                w.reino.eraConquistada = 3;
                w.reino.eraForcada = 3;
                w.escolher("chama_final", "aprisionar");
                w.dormir(false);
                w.relogio.minutos = 21 * 60;  // de noite, o cristal vivo brilha
                w.jogador.pos = {31.0f * 16, 20.0f * 16};
                verificar(w.coroaEterna() && w.marcos.contains("coroa:cristal"), "o final da Queda abre a Quinta Era, Coroa Eterna");
            }
            if (quadro_ == 12) {
                verificar(cena.aberto(Painel::Leitura), "o epílogo abre na tela");
                capturar("111_coroa_epilogo");
            }
            if (quadro_ == 14) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_E);  // o relatório da manhã, se estiver por baixo
            if (quadro_ == 90) {
                verificar(w.estiloVisual() == "coroa", "o vilarejo da Coroa Eterna usa a arte própria (1.20)");
                capturar("112_coroa_vilarejo");
                w.relogio.minutos = 12 * 60;  // 1.20: e de dia, com o chão e o cristal novos
            }
            if (quadro_ == 110) capturar("114_coroa_dia");
            if (quadro_ == 112) proxima();
            return;
        }
        case 64: {  // 1.36: o chamado do reinado: a escolha, a brasa, as grandes obras e os emissários
            auto quem = [&](const char* traco) {
                for (Membro& m : w.linhagem.membros)
                    if (m.id == w.linhagem.atual) m.tracos = {traco};
                w.chamado.id.clear(), w.chamado.alvo.clear(), w.chamado.cumprido = false;
            };
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                if (!w.coroaEterna()) {  // a etapa sozinha (-Etapa 64): espera o anúncio da era passar
                    w.marcar("final:aprisionar", "", true), w.marcar("era:coroa_eterna", "", true);
                    w.reino.eraForcada = 3;
                    quadro_ = -500;
                    return;
                }
                for (const char* r : {"ouro", "madeira", "pedra", "comida", "cristal"}) w.inventario.definir(r, 6000);
                w.relogio.minutos = 12 * 60;
                quem("valente");
                w.estadoRegioes["floresta"].corrupcao = 99.0f;
                w.chamado.oferecido = 0;
            }
            if (quadro_ == 5 && !cena.aberto(Painel::Chamado)) {  // sem abrir à força: espera os anúncios passarem
                if (++espera_ < 1500) quadro_ = 4;
                else verificar(false, "a escolha do chamado se abre sozinha");
            }
            if (quadro_ == 16) {
                verificar(cena.aberto(Painel::Chamado) && w.chamadosOferecidos().size() == 2, "o chamado do reinado oferece dois caminhos (1.36)");
                capturar("115_chamado_escolha");
            }
            if (quadro_ == 18) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 24) {
                verificar(w.chamado.id == "cacar" && !cena.aberto(Painel::Chamado), "E aceita o chamado");
                const BrasaDef& b = *ctx_.dados.chamados.brasa(w.chamado.alvo);
                w.entrarRegiao(b.regiao, b.tile + glm::ivec2(-3, 0), Direcao::Direita);
            }
            if (quadro_ > 24 && quadro_ < 100) w.jogador.vida = w.jogador.vidaMax;
            if (quadro_ == 60) capturar("116_chamado_brasa");
            if (quadro_ == 62) {
                for (auto [e, p, i] : w.reg.view<const Posicao, Inimigo>().each())
                    if (i.tipo == ctx_.dados.chamados.brasa(w.chamado.alvo)->inimigo) {
                        i.vida = 1;
                        w.jogador.pos = p.v + glm::vec2(0, 14);
                        w.jogador.dir = Direcao::Cima;
                    }
                w.golpearComEspada();
                verificar(w.chamado.cumprido && w.forcaDoEco() < ctx_.dados.coroa.ecoForca, "vencer a brasa cumpre o chamado e enfraquece o eco");
            }
            if (quadro_ == 100) {
                w.entrarRegiao("vilarejo", {30, 26}, Direcao::Baixo);
                quem("sabio");
                w.aceitarChamado("obra");
                int prontas = 0;
                for (const std::string& o : ctx_.dados.chamados.obras) {
                    w.marcar("grande_obra:" + o, "", true);
                    bool feita = w.obraDoTipo(o) != nullptr;
                    for (int raio = 0; raio < 34 && !feita; ++raio)
                        for (int dy = -raio; dy <= raio && !feita; ++dy)
                            for (int dx = -raio; dx <= raio && !feita; ++dx)
                                if (std::max(std::abs(dx), std::abs(dy)) == raio && w.podeConstruir(o, glm::ivec2(30 + dx, 26 + dy))) feita = !w.construir(o, glm::ivec2(30 + dx, 26 + dy)).empty();
                    for (auto& b : w.reino.construcoes)
                        if (b.defId == o) b.constructed = true, prontas += feita;
                }
                verificar(prontas == 3, "as três grandes obras acham lugar no vilarejo");
            }
            if (quadro_ >= 102 && quadro_ < 222) {  // farol, biblioteca, jardim: etapa 2 e etapa 3
                const int k = (quadro_ - 102) / 40, q = (quadro_ - 102) % 40;
                const std::string o = ctx_.dados.chamados.obras[k];
                if (q == 0 || q == 18) {
                    if (q == 0) w.chamado.id = "obra", w.chamado.alvo = o, w.chamado.cumprido = false;
                    w.chamado.proximo = 0;
                    const BuildingData* b = w.obraDoTipo(o);
                    verificar(b && w.melhorarConstrucao(b->id), o + ": sobe para a etapa " + std::to_string(q ? 3 : 2));
                    if (b) w.jogador.pos = w.pontoPorta(*b) + glm::vec2(0, 14);
                }
                if (q == 16 && k == 0) capturar("117_obra_farol_etapa2");
                if (q == 38) {
                    verificar(w.chamado.cumprido, o + ": a última etapa cumpre o chamado");
                    capturar(std::format("{}_obra_{}", 118 + k, o));
                }
            }
            if (quadro_ == 224) w.relogio.minutos = 21 * 60 + 30;  // de noite
            if (quadro_ == 225) w.jogador.pos = w.pontoPorta(*w.obraDoTipo("farol")) + glm::vec2(0, 14);
            if (quadro_ == 250) {
                capturar("121_obra_farol_noite");
            }
            if (quadro_ == 254) {
                w.relogio.minutos = 12 * 60;
                quem("carismatico");
                w.marcar(ctx_.dados.mundo.requer, "", true);  // 1.39: com a estrada limpa são cinco povos
                verificar(w.aceitarChamado("unir"), "o chamado para unir os povos");
                cena.abrirChamado();
            }
            if (quadro_ == 262) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 268) {
                verificar(w.chamado.proximo > w.relogio.dia, "E manda o emissário");
                capturar("122_chamado_unir");
            }
            if (quadro_ == 270) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 290) capturar("123_chamado_fita");
            if (quadro_ == 292) in.simularToque(SDL_SCANCODE_Y);
            if (quadro_ == 298) in.simularToque(SDL_SCANCODE_W);  // a família, com a linha do chamado
            if (quadro_ == 304) capturar("124_familia_chamado");
            if (quadro_ == 306) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 312) proxima();
            return;
        }
        case 65: {  // 1.37: o destino dos irmãos e a coroa contestada
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            auto achar = [&](const std::string& nome) -> Membro* {
                const auto it = std::ranges::find(w.linhagem.membros, nome, &Membro::nome);
                return it == w.linhagem.membros.end() ? nullptr : &*it;
            };
            if (quadro_ == 1) {
                // Uma família de três gerações: o fundador, três filhos (um reina) e, depois, a neta
                w.linhagem = {};
                auto por = [&](const char* nome, int pai, std::vector<std::string> tracos) {
                    Membro m;
                    m.id = w.linhagem.proximoId++, m.nome = nome, m.genitor = pai, m.tracos = std::move(tracos), m.nasceu = 1;
                    w.linhagem.membros.push_back(m);
                    return m.id;
                };
                const int avo = por("Aren", 0, {"valente"});
                w.linhagem.membro(avo)->reinou = 1, w.linhagem.membro(avo)->vivo = false;
                const int rei = por("Joren", avo, {"sabio", "frugal"});
                por("Petra", avo, {"valente", "forte"});
                por("Davan", avo, {"carismatico", "frugal"});
                w.linhagem.membro(rei)->reinou = 2;
                w.linhagem.atual = rei, w.linhagem.reinado = 2, w.linhagem.inicioReinado = w.relogio.dia;
                por("Selma", rei, {"valente", "sabio"});
                for (const char* r : {"ouro", "comida"}) w.inventario.definir(r, 2000);
                w.marcar(ctx_.dados.mundo.requer, "", true);
                if (std::ranges::find(w.alas, ctx_.dados.guarda.requerAla) == w.alas.end()) w.alas.push_back(ctx_.dados.guarda.requerAla);
                w.esquadras.clear();
                w.formarEsquadra(ctx_.dados.guarda.tipos.front().id);
                w.relogio.minutos = 12 * 60;
            }
            if (quadro_ > 1 && quadro_ < 8) return;
            if (quadro_ == 8) {
                if (!cena.pilha().empty() || !cena.cartao().empty()) {
                    in.simularToque(SDL_SCANCODE_ESCAPE);
                    if (++espera_ < 4000) quadro_ = 6;
                    return;
                }
                in.simularToque(SDL_SCANCODE_Y);
            }
            if (quadro_ == 14) in.simularToque(SDL_SCANCODE_W);  // de baixo para cima: o chamado (se houver) e os irmãos
            if (quadro_ == 16 && w.coroaEterna()) in.simularToque(SDL_SCANCODE_W);
            if (quadro_ == 22) {
                verificar(cena.aberto(Painel::Familia) && w.irmaosDoReinado().size() == 2, "a família mostra os dois irmãos de quem reina (1.37)");
                capturar("125_familia_irmaos");
            }
            if (quadro_ == 24) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 32) {
                verificar(cena.aberto(Painel::Irmao), "E abre o destino do irmão");
                capturar("126_irmao_destinos");
            }
            if (quadro_ == 34) in.simularToque(SDL_SCANCODE_E);  // a primeira opção: governar uma aldeia
            if (quadro_ == 42) {
                verificar(achar("Davan") && achar("Davan")->destino.starts_with("aldeia:"), "E manda Davan governar uma aldeia");
                const int esq = w.esquadras.empty() ? 0 : w.esquadras.front().id;
                const float antes = esq ? w.forcaDaEsquadra(w.esquadras.front()) : 0.0f;
                verificar(esq && w.destinar(achar("Petra")->id, "esquadra:" + std::to_string(esq)) && w.forcaDaEsquadra(w.esquadras.front()) > antes * 1.3f,
                          "Petra comanda a esquadra, que fica mais forte");
            }
            if (quadro_ == 50) capturar("127_familia_com_destinos");
            if (quadro_ == 52) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 56) in.simularToque(SDL_SCANCODE_U);
            if (quadro_ == 64) capturar("128_guarda_comandante");
            if (quadro_ == 66) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 70) {  // agora Petra passa o reinado esquecida e a coroa vai para a Selma
                achar("Petra")->destino.clear();
                achar("Petra")->magoa = 72.0f;
                verificar(w.quemVaiContestar() == achar("Petra"), "quem foi esquecida vai contestar");
                verificar(w.passarCoroa(achar("Selma")->id) && w.pretendente() == achar("Petra"), "a coroa passa e Petra a contesta");
                espera_ = 0;
            }
            if (quadro_ == 74 && !cena.aberto(Painel::Disputa)) {  // sem abrir à força: espera os anúncios passarem
                if (++espera_ < 3000) quadro_ = 73;
                else verificar(false, "a disputa se abre sozinha");
            }
            if (quadro_ == 84) {
                verificar(cena.aberto(Painel::Disputa), "a coroa contestada se abre sozinha");
                capturar("129_disputa");
            }
            if (quadro_ == 86) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 90) in.simularToque(SDL_SCANCODE_Y);
            if (quadro_ == 98) {
                verificar(cena.aberto(Painel::Familia) && w.pretendente(), "Esc deixa para depois, e a família lembra");
                capturar("130_familia_disputa");
            }
            if (quadro_ == 100) in.simularToque(SDL_SCANCODE_E);  // a primeira linha: resolver
            if (quadro_ == 106) in.simularToque(SDL_SCANCODE_E);  // dar terras
            if (quadro_ == 112) verificar(!w.pretendente() && w.inventario.quantidade("ouro") < 2000, "dar terras encerra a disputa");
            if (quadro_ == 130) proxima();
            return;
        }
        case 66: {  // 1.39: o emissário na praça, os cinco povos e um conflito pelo mapa das Terras
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            const DadosDiplomacia& dd = ctx_.dados.diplomacia;
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 900);
                w.marcar(ctx_.dados.mundo.requer, "", true);
                w.chamado.id.clear();  // só o que é desta etapa na tela
                w.esquadras.clear();
                w.esquadras.push_back({w.proximaEsquadra++, "lanceiros", "Lobos de Valdren", "reserva", 8, 3});
                w.marcos.erase("recebeu:elfos");
                w.diplomacia = {};
                w.diplomacia.conflito = {"bosque", w.relogio.dia, w.relogio.dia + dd.dura, 0.0f, "", 0};
                w.diplomacia.visita = {"elfos", "saudacao", w.relogio.dia, false};
                w.diplomacia.proximaVisita = w.relogio.dia + 5;
                w.mudarRelacao("elfos", 5.0f - w.relacaoCom("elfos"));
                w.relogio.minutos = 10 * 60;
                w.sincronizarEmissario();
                w.jogador.pos = {dd.lugar.x * 16.0f + 8, dd.lugar.y * 16.0f + 28};
                w.jogador.dir = Direcao::Cima;
                espera_ = 0;
            }
            if (quadro_ > 1 && quadro_ < 8) return;
            if (quadro_ == 8 && (!cena.pilha().empty() || !cena.cartao().empty())) {
                in.simularToque(SDL_SCANCODE_ESCAPE);
                if (++espera_ < 4000) quadro_ = 6;
                return;
            }
            if (quadro_ == 40) {
                verificar(w.alvo().tipo == TipoInteracao::Receber, "o emissário dos elfos espera na praça (1.39)");
                capturar("142_emissario_na_praca");
            }
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 52) {
                verificar(cena.aberto(Painel::Audiencia) && w.relogio.parado, "E abre a audiência e o relógio para");
                capturar("143_audiencia");
                abatesAntes_ = w.inventario.quantidade("comida");
            }
            if (quadro_ == 54) in.simularToque(SDL_SCANCODE_E);  // a primeira resposta: servir um banquete
            if (quadro_ == 62) {
                verificar(w.diplomacia.visita.ouvida && w.relacaoCom("elfos") == 13.0f && w.inventario.quantidade("comida") == abatesAntes_ - 25, "o banquete agrada os elfos");
                capturar("144_audiencia_resposta");
            }
            if (quadro_ == 64) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 72) {
                verificar(!cena.aberto(Painel::Audiencia), "E fecha a audiência");
                in.simularToque(SDL_SCANCODE_T);
            }
            if (quadro_ >= 80 && quadro_ < 96 && quadro_ % 4 == 0 && cena.povoNosVizinhos() != "elfos") in.simularToque(SDL_SCANCODE_D);
            if (quadro_ == 100) {
                verificar(cena.aberto(Painel::Vizinhos) && cena.povoNosVizinhos() == "elfos", "os vizinhos mostram os cinco povos, e D anda entre eles");
                capturar("145_vizinhos_elfos");
            }
            if (quadro_ == 102) in.simularToque(SDL_SCANCODE_T);
            if (quadro_ == 110) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 118) in.simularClique(ke::BotaoMouse::Esquerdo, {80, 66});  // o Bosque Branco, no canto do mapa
            if (quadro_ == 126) {
                verificar(cena.painelRegioesAberto() && cena.lugarNoMapa() == "povo:elfos", "o clique escolhe a terra dos elfos no mapa");
                capturar("146_mapa_conflito");
            }
            if (quadro_ == 128) in.simularToque(SDL_SCANCODE_W);  // dá a volta: a última ordem é a esquadra lutar por eles
            if (quadro_ == 130) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 138) {
                verificar(!w.esquadras.empty() && w.esquadras[0].posto == "guerra:elfos", "a esquadra parte para lutar ao lado dos elfos");
                in.simularToque(SDL_SCANCODE_S);  // de volta à primeira: o presente
            }
            if (quadro_ == 140) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 148) {
                verificar(w.diplomacia.presenteDia.contains("elfos"), "o presente parte pelo mapa");
                capturar("147_mapa_guerra");
            }
            if (quadro_ == 150) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 156) {
                in.simularMouse({-1, -1});
                w.dormir(false);
                w.relogio.minutos = 10 * 60;
                verificar(w.diplomacia.conflito.balanca > 0.0f && w.diplomacia.conflito.apoio == "elfos", std::format("a noite de luta pende para os elfos ({:.0f})", w.diplomacia.conflito.balanca));
            }
            if (quadro_ == 166) capturar("148_manha_do_conflito");
            if (quadro_ == 168) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 176) in.simularToque(SDL_SCANCODE_Y);
            if (quadro_ == 184) capturar("149_familia_povos");
            if (quadro_ == 186) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 194) {
                w.esquadras.clear();
                w.diplomacia = {};
                w.diplomacia.proximaVisita = 9999;
                proxima();
            }
            return;
        }
        case 67: {  // 1.40: a viagem pelo mapa e as cinco terras, a pé
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            static const char* const TERRAS[] = {"tribos", "anoes", "ordem", "culto"};
            if (quadro_ == 1) {
                for (const char* r : {"madeira", "pedra", "ouro", "comida"}) w.inventario.definir(r, 900);
                w.marcar(ctx_.dados.mundo.requer, "", true);
                w.chamado.id.clear();
                w.hordaDia = 0;
                w.diplomacia = {};
                w.diplomacia.proximaVisita = 9999;
                for (const char* p : {"elfos", "tribos", "anoes", "ordem", "culto"}) w.mudarRelacao(p, 30.0f - w.relacaoCom(p));
                w.marcos.erase("conheceu:elfos");
                w.relogio.minutos = 9 * 60;
                espera_ = 0;
            }
            if (quadro_ > 1 && quadro_ < 8) return;
            if (quadro_ == 8 && (!cena.pilha().empty() || !cena.cartao().empty())) {
                in.simularToque(SDL_SCANCODE_ESCAPE);
                if (++espera_ < 4000) quadro_ = 6;
                return;
            }
            if (quadro_ == 10) in.simularToque(SDL_SCANCODE_R);
            if (quadro_ == 18) in.simularClique(ke::BotaoMouse::Esquerdo, {80, 66});  // o Bosque Branco
            if (quadro_ == 22) in.simularToque(SDL_SCANCODE_S);                       // do presente para a viagem
            if (quadro_ == 28) {
                in.simularMouse({-1, -1});
                verificar(cena.painelRegioesAberto() && cena.lugarNoMapa() == "povo:elfos", "o mapa oferece a viagem ao Bosque Branco (1.40)");
                capturar("150_mapa_viagem");
            }
            if (quadro_ == 30) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 38) verificar(w.regiaoAtual == "terra_elfos" && !cena.painelRegioesAberto() && w.relogio.minutos >= 10 * 60, "E parte, e a estrada leva uma hora");
            if (quadro_ == 170) capturar("151_bosque_chegada");
            if (quadro_ == 172 && w.terraAtual()) {
                const glm::ivec2 l = w.terraAtual()->lider;
                w.jogador.pos = {l.x * 16.0f + 8, l.y * 16.0f + 30};
                w.jogador.dir = Direcao::Cima;
            }
            if (quadro_ == 230) {
                verificar(w.alvo().tipo == TipoInteracao::Liderar, "a Rainha espera diante do salão");
                capturar("152_bosque_lider");
            }
            if (quadro_ == 232) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 242) {
                verificar(cena.aberto(Painel::Audiencia), "E abre a conversa com quem lidera");
                capturar("153_conversa_lider");
                in.simularToque(SDL_SCANCODE_E);  // a primeira: ouvir uma história
            }
            if (quadro_ == 252) {
                verificar(w.relacaoCom("elfos") == 30.0f + ctx_.dados.diplomacia.ganhoConversa, "a história aproxima os dois povos");
                capturar("154_historia");
                in.simularToque(SDL_SCANCODE_E);
            }
            if (quadro_ == 262) {
                verificar(cena.aberto(Painel::Audiencia), "e a conversa continua");
                capturar("154b_conversa_continua");
            }
            if (quadro_ == 263 || quadro_ == 265) in.simularToque(SDL_SCANCODE_S);  // do presente até despedir-se, passando pelo tratado
            if (quadro_ == 267) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 274) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 284) {
                verificar(!cena.aberto(Painel::Audiencia), "até a despedida");
                const LugarTerraDef& l = w.terraAtual()->lugar;
                w.jogador.pos = {l.tile.x * 16.0f + 8, l.tile.y * 16.0f + 26};
                w.jogador.dir = Direcao::Cima;
                w.jogador.vida = 10;
            }
            if (quadro_ == 340) capturar("155_bosque_lugar");
            if (quadro_ == 342) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 352) verificar(w.jogador.vida == w.jogador.vidaMax && w.diplomacia.bencaoDia.contains("elfos"), "a árvore cura quem é amigo");
            // As outras quatro: 150 quadros cada uma (a chegada, o povo falando)
            if (quadro_ >= 360 && quadro_ < 960) {
                const int k = (quadro_ - 360) / 150, q = (quadro_ - 360) % 150;
                const std::string povo = TERRAS[k];
                if (q == 0) {
                    w.entrarRegiao("vilarejo", {60, 18}, Direcao::Esquerda);
                    w.relogio.minutos = povo == "culto" ? 17.9f * 60 : 11 * 60;
                    verificar(w.viajar(povo), "a viagem até " + ctx_.dados.faccoes.faccao(povo)->lar);
                    const glm::ivec2 l = w.terraAtual()->lider;
                    w.jogador.pos = {l.x * 16.0f + 8, l.y * 16.0f + 46};
                }
                if (q == 134) {
                    float melhor = 1e9f;
                    entt::entity quem = entt::null;
                    for (auto [e, p, v] : w.reg.view<const Posicao, const Vizinho>().each())
                        if (const float d = glm::distance(p.v, w.jogador.pos); d < melhor) melhor = d, quem = e;
                    if (quem != entt::null) w.falarComVizinho(quem);
                }
                if (q == 145) capturar(std::format("{}_terra_{}", 156 + k, povo));
            }
            if (quadro_ == 962) {
                w.jogador.pos = {21 * 16.0f + 8, 28 * 16.0f};
                in.simularSegurar(SDL_SCANCODE_S, true);
            }
            if (quadro_ == 1060) {
                in.limparSimulacao();
                verificar(w.noVilarejo(), "a saída de baixo leva de volta a Valdren");
                capturar("160_volta_a_valdren");
                w.diplomacia = {};
                w.diplomacia.proximaVisita = 9999;
                w.relogio.minutos = 10 * 60;
                proxima();
            }
            return;
        }
        case 68: {  // 1.38: o livro da família e a nova dinastia (o último passo troca de cena e de partida)
            if (cena.decisaoAberta() && quadro_ % 5 == 0) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 1) {
                if (!w.coroaEterna()) {  // a etapa sozinha (-Etapa 68)
                    w.marcar("final:aprisionar", "", true), w.marcar("era:coroa_eterna", "Coroa da Chama", true);
                    w.reino.eraForcada = 3;
                    quadro_ = -500;
                    return;
                }
                w.linhagem = {};
                auto por = [&](const char* nome, int pai, std::vector<std::string> tracos, int reinou) {
                    Membro m;
                    m.id = w.linhagem.proximoId++, m.nome = nome, m.genitor = pai, m.tracos = std::move(tracos), m.nasceu = 1, m.reinou = reinou;
                    w.linhagem.membros.push_back(m);
                    return m.id;
                };
                const int avo = por("Aren", 0, {"valente"}, 1), rei = por("Joren", avo, {"sabio", "frugal"}, 2);
                w.linhagem.membro(por("Davan", avo, {"carismatico"}, 0))->destino = "aldeia:pedra_alta";
                const int neta = por("Petra", rei, {"valente", "sabio"}, 3);
                w.linhagem.membro(avo)->vivo = false, w.linhagem.membro(rei)->vivo = false;
                for (int k = 2; k <= 3; ++k) {
                    std::erase_if(w.cronicas, [&](const EntradaCronica& c) { return c.marco == std::format("sucessao:{}", k); });
                    w.marcos.erase(std::format("sucessao:{}", k));
                    w.linhagem.reinado = k;
                    w.marcar(std::format("sucessao:{}", k), k == 2 ? "Joren" : "Petra", true);
                }
                w.linhagem.atual = neta, w.linhagem.inicioReinado = w.relogio.dia;
                w.linhagem.disputa = 0;
                for (const char* q : {"lamina_hadrian", "calice_colheita", "coroa_ferro"}) w.ganharReliquia(q);
                w.chamado = {};
                w.chamado.oferecido = 3;
                w.chamado.feitos = {{"cacar", "floresta", 1}, {"unir", "", 2}, {"obra", ctx_.dados.chamados.obras.front(), 3}};
                w.relogio.minutos = 12 * 60;
                w.marcar("dinastia:completa");
                espera_ = 0;
            }
            if (quadro_ == 5 && !cena.aberto(Painel::Dinastia)) {  // sem abrir à força: espera os anúncios passarem
                if (++espera_ < 3000) quadro_ = 4;
                else verificar(false, "o livro da família se abre sozinho");
            }
            if (quadro_ == 14) {
                verificar(cena.aberto(Painel::Dinastia) && cena.paginasDoLivro() == 5 && w.forcaDoEco() == 0.0f, "com três chamados o eco se cala e o livro da família se abre (1.38)");
                capturar("131_livro_capa");
            }
            if (quadro_ == 16) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 22) capturar("132_livro_fundador");
            if (quadro_ == 24 || quadro_ == 34) in.simularToque(SDL_SCANCODE_D);
            if (quadro_ == 30) capturar("133_livro_segundo_reinado");
            if (quadro_ == 40) capturar("134_livro_terceiro_reinado");
            if (quadro_ == 42) in.simularToque(SDL_SCANCODE_D);
            if (quadro_ == 48) {
                verificar(cena.paginaDoLivro() == 4, "A/D viram as páginas até o fecho");
                capturar("135_livro_fecho");
            }
            if (quadro_ == 50) in.simularToque(SDL_SCANCODE_S);  // fundar uma nova dinastia
            if (quadro_ == 54) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 60) {
                verificar(cena.aberto(Painel::Heranca) && cena.passoDaHeranca() == 0, "a escolha do nome se abre");
                in.simularToque(SDL_SCANCODE_W);  // dá a volta: o último nome, Petra
            }
            if (quadro_ == 66) capturar("136_heranca_nome");
            if (quadro_ == 68) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 76) capturar("137_heranca_reliquia");
            if (quadro_ == 78) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 90) {
                verificar(cena.passoDaHeranca() == 2, "o último passo é o espaço do save");
                in.simularToque(SDL_SCANCODE_W);  // do primeiro vazio para o ocupado, o desta partida
            }
            if (quadro_ == 94) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 100) {
                verificar(cena.aberto(Painel::Heranca) && w.linhagem.membros.size() == 4, "um espaço ocupado pede confirmação");
                capturar("138_heranca_espaco");
            }
            if (quadro_ == 102) in.simularToque(SDL_SCANCODE_S);
            if (quadro_ == 106) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 130) {  // já é outra partida, em outro espaço
                verificar(w.dinastia.numero == 2 && w.herdeiro().nome == "Petra" && w.relogio.dia == 1 && !w.dinastia.reliquia.empty() && ctx_.slot == SLOTS[1],
                          "a segunda dinastia começa no espaço vazio, com o nome e a herança");
                const auto antiga = ctx_.saves->carregar(SLOTS[0]);
                verificar(antiga && antiga->linhagem.reinado == 3, "a primeira dinastia continua salva no espaço dela");
                verificar(ctx_.saves->existe(SLOTS[1]), "a nova já nasce salva");
                capturar("139_nova_dinastia");
            }
            if (quadro_ == 132) in.simularToque(SDL_SCANCODE_E);
            if (quadro_ == 190) capturar("140_nova_dinastia_vilarejo");
            if (quadro_ == 192) in.simularToque(SDL_SCANCODE_Y);
            if (quadro_ == 200) capturar("141_nova_dinastia_familia");
            if (quadro_ == 202) in.simularToque(SDL_SCANCODE_ESCAPE);
            if (quadro_ == 210) proxima();
            return;
        }
        case 69:
            w.reino.eraForcada = 0;
            w.reino.eraVisual = 0.0f;
            terminar();
            return;
        }
        return;
    }

    switch (etapa_) {
    case 0:  // chegada
        if (quadro_ == 60) {
            verificar(cena.carregou(), "mapa e dados carregados");
            capturar("02_vilarejo_inicio");
            proxima();
        }
        return;
    case 1:  // andar para a direita segurando D
        if (quadro_ == 1) {
            xInicial_ = w.jogador.pos.x;
            in.simularSegurar(SDL_SCANCODE_D, true);
        }
        if (quadro_ == 40) capturar("03_andando");
        if (quadro_ == 55) {
            in.limparSimulacao();
            verificar(w.jogador.pos.x - xInicial_ > 40.0f, std::format("herói andou {:.0f} px para a direita", w.jogador.pos.x - xInicial_));
            proxima();
        }
        return;
    case 2:  // cortar a primeira árvore, golpe a golpe
        if (quadro_ == 1) {
            // Árvore acessível mais perto do herói
            alvo_ = entt::null;
            float dist = 1e9f;
            const Jogador original = w.jogador;
            for (auto [e, p, c] : w.reg.view<Posicao, Coletavel>().each()) {
                if (c.tipo != "arvore" || c.esgotado) continue;
                const float d = glm::distance(p.v, original.pos);
                if (d >= dist) continue;
                if (posicionarJunto(w, e)) dist = d, alvo_ = e;
                w.jogador = original;
            }
            verificar(alvo_ != entt::null && posicionarJunto(w, alvo_), "achou uma árvore acessível");
            return;
        }
        if (quadro_ % 24 == 0 && quadro_ <= 72) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ == 54) capturar("04_cortando");
        if (quadro_ == 100) {
            verificar(w.reg.get<Coletavel>(alvo_).esgotado, "árvore virou toco após 3 golpes");
            verificar(w.inventario.quantidade("madeira") == 3, std::format("madeira = {} (esperado 3)", w.inventario.quantidade("madeira")));
            proxima();
        }
        return;
    case 3: {  // juntar o resto dos recursos para a casa
        const BuildingData* casa = w.reino.construcao("casa_herdeiro");
        if (w.inventario.tem(w.def(*casa)->nivel(2)->custo)) {
            capturar("05_recursos_juntados");
            proxima();
            return;
        }
        const bool feito = alvo_ == entt::null || !w.reg.valid(alvo_) ||
                           (w.reg.all_of<Coletavel>(alvo_) && w.reg.get<Coletavel>(alvo_).esgotado) ||
                           (w.reg.all_of<Saqueavel>(alvo_) && w.reg.get<Saqueavel>(alvo_).aberto);
        if (feito) {
            alvo_ = proximoAlvo(w);
            if (alvo_ == entt::null || !posicionarJunto(w, alvo_)) {
                verificar(false, "há recursos suficientes no mapa para a casa");
                terminar();
                return;
            }
            quadro_ = 0;
            return;
        }
        if (quadro_ % 22 == 0) in.simularToque(SDL_SCANCODE_E);
        return;
    }
    case 4:  // ir até a porta e abrir o painel
        if (quadro_ == 1) {
            const BuildingData* casa = w.reino.construcao("casa_herdeiro");
            w.jogador.pos = w.pontoPorta(*casa) + glm::vec2(0, 9);
            w.jogador.dir = Direcao::Cima;
        }
        if (quadro_ == 15) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ == 30) {
            verificar(cena.painelAberto() == "casa_herdeiro", "E na porta abre o painel da construção");
            capturar("06_painel_casa");
            proxima();
        }
        return;
    case 5:  // confirmar a reconstrução
        if (quadro_ == 5) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ == 20) capturar("07_reconstruindo");
        if (quadro_ == 120) {
            verificar(w.reino.construcao("casa_herdeiro")->level == 2, "casa subiu para o nível 2 (Casa Reconstruída)");
            verificar(ctx_.saves->existe(), "salvamento automático após a obra");
            capturar("08_casa_reconstruida");
            proxima();
        }
        return;
    case 6: {  // conversar com o Bram até o fim
        const entt::entity bram = w.morador("bram");
        if (quadro_ == 1) {
            verificar(bram != entt::null, "Bram existe no vilarejo");
            w.reg.get<Agenda>(bram).dormindo = false;
            w.jogador.pos = w.reg.get<Posicao>(bram).v + glm::vec2(0, 14);
            w.jogador.dir = Direcao::Cima;
            w.reg.get<Movimento>(bram).caminho.clear();
        }
        if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ == 30) verificar(cena.conversa().has_value() && cena.conversa()->npc == "bram", "E perto do Bram abre a conversa");
        if (quadro_ == 120) capturar("08c_dialogo_bram");
        if (quadro_ > 130 && cena.conversa() && quadro_ % 12 == 0) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ > 130 && !cena.conversa()) {
            const auto& rel = w.reg.get<Relacionamento>(bram);
            verificar(rel.afinidade == 25 && rel.conheceu, std::format("amizade com Bram subiu para {} na primeira conversa", rel.afinidade));
            verificar(!w.reg.get<Agenda>(bram).conversando, "Bram volta à rotina depois da conversa");
            proxima();
        }
        if (quadro_ > 600) {
            verificar(false, "conversa terminou");
            terminar();
        }
        return;
    }
    case 7:  // dormir pela casa: novo dia
        if (quadro_ == 1) {
            const BuildingData* casa = w.reino.construcao("casa_herdeiro");
            w.jogador.pos = w.pontoPorta(*casa) + glm::vec2(0, 9);
            w.jogador.dir = Direcao::Cima;
        }
        if (quadro_ == 10) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ == 20) in.simularToque(SDL_SCANCODE_S);  // "Dormir até amanhã"
        if (quadro_ == 26) capturar("08d_painel_dormir");
        if (quadro_ == 30) in.simularToque(SDL_SCANCODE_E);
        if (quadro_ == 60) verificar(cena.emTransicao(), "a tela escurece ao dormir");
        if (quadro_ == 200) {
            verificar(w.relogio.dia == 2 && w.relogio.minutos < 6 * 60 + 30, std::format("acordou no dia {} às {}", w.relogio.dia, w.relogio.textoHora()));
            verificar(!w.reg.get<Relacionamento>(w.morador("bram")).falouHoje, "novo dia libera nova conversa");
            verificar(cena.relatorioAberto(), "de manhã aparece o relatório");
            capturar("08e_novo_dia");
        }
        if (quadro_ == 205) in.simularToque(SDL_SCANCODE_E);  // fecha o relatório
        if (quadro_ == 215) {
            inventarioSalvo_ = w.inventario.todos();
            esgotadosSalvos_ = contarEsgotados(w);
            proxima();
        }
        return;
    case 8:  // menu de pausa → voltar ao título (que também salva)
        if (quadro_ == 5) in.simularToque(SDL_SCANCODE_ESCAPE);
        // "Voltar ao título" é a 5ª opção (Continuar, Salvar, Opções, Controles, Voltar...)
        if (quadro_ == 10 || quadro_ == 13 || quadro_ == 16 || quadro_ == 19) in.simularToque(SDL_SCANCODE_S);
        if (quadro_ == 25) {
            verificar(cena.pausado(), "Esc abre o menu de pausa");
            capturar("08b_menu_pausa");
        }
        if (quadro_ == 30) {
            in.simularToque(SDL_SCANCODE_RETURN);
            fase_ = 1;
            etapa_ = 0;
            quadro_ = 0;
        }
        return;
    }
}

}
