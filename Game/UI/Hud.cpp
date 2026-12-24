#include "Game/UI/Hud.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "Game/App/Contexto.h"
#include "Game/Data/Genero.h"
#include "Game/UI/Brasao.h"

namespace koa {

namespace {

// Recursos sempre na mesma ordem na interface (o cristal só depois das minas)
const char* ORDEM_RECURSOS[] = {"madeira", "pedra", "ouro", "comida", "cristal"};

// Corta o texto na largura (sem partir letra acentuada) e põe reticências
std::string caber(const ke::BitmapFont& f, std::string t, int largura) {
    if (f.largura(t) <= largura) return t;
    while (!t.empty() && f.largura(t + "...") > largura) {
        t.pop_back();
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();
        if (!t.empty() && static_cast<unsigned char>(t.back()) >= 0xC0) t.pop_back();
    }
    return t + "...";
}

// "Ouro" vira "ouro" (os nomes dos recursos começam com letra sem acento)
std::string minusculo(std::string t) {
    if (!t.empty()) t[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(t[0])));
    return t;
}

}

std::vector<std::string> quebrarLinhas(const ke::BitmapFont& f, const std::string& texto, int largura) {
    std::vector<std::string> linhas;
    std::string atual, palavra;
    auto fechar = [&] {
        if (palavra.empty()) return;
        const std::string teste = atual.empty() ? palavra : atual + " " + palavra;
        if (!atual.empty() && f.largura(teste) > largura) {
            linhas.push_back(atual);
            atual = palavra;
        } else {
            atual = teste;
        }
        palavra.clear();
    };
    for (char c : texto) {
        if (c == ' ') fechar();
        else palavra += c;
    }
    fechar();
    if (!atual.empty()) linhas.push_back(atual);
    return linhas;
}

void Hud::atualizar(float dt) {
    for (auto& a : avisos_) a.vida -= dt;
    std::erase_if(avisos_, [](const Aviso& a) { return a.vida <= 0.0f; });
    for (auto& [k, v] : pulso_) v = std::max(0.0f, v - dt);
    tempoDica_ = std::max(0.0f, tempoDica_ - dt);
}

void Hud::acertarRelogio(const Relogio& r) {
    const int m = static_cast<int>(r.minutos);
    quandoVisto_ = std::format("{} {}, {:02}:{:02}", nomeEstacao(r.estacao()), r.diaDaEstacao(), (m / 60) % 24, m % 60);
}

void Hud::aviso(std::string texto, glm::vec4 c) {
    // O mesmo aviso de novo só renova o que já está na tela
    for (auto& a : avisos_)
        if (a.texto == texto) {
            a.vida = 3.0f;
            return;
        }
    // Fase 17: cada aviso novo também vai para o histórico (N), com dia e hora
    historico_.push_front({texto, c, quandoVisto_});
    if (historico_.size() > 60) historico_.pop_back();
    avisos_.push_back({std::move(texto), c, 3.0f});
    if (avisos_.size() > 4) avisos_.erase(avisos_.begin());
}

bool Hud::mostraCristal(const World& w) { return w.inventario.quantidade("cristal") > 0 || w.visitadas.contains("minas"); }

float Hud::tecla(ke::Renderer2D& r, glm::vec2 p, const std::string& nome) { return desenharTecla(r, f_, p, nome); }

void Hud::rodapeTeclas(ke::Renderer2D& r, const std::string& texto, float y) {
    // Fora do painel (no pé da tela) o rodapé leva fundo próprio
    const glm::vec4 a = desenharRodape(r, f_, texto, {320, y}, painelFim_ > 0.0f && y > painelFim_);
    if (a.z > 0.0f) cliques.area({a.x, a.y}, {a.z, a.w}, Cliques::FECHAR);
}

float Hud::fita(ke::Renderer2D& r, float x, float y, const std::string& texto, glm::vec4 lado, bool direita, const std::string& nomeTecla, float alfa) {
    const float lt = static_cast<float>(f_.largura(texto));
    const float lk = nomeTecla.empty() ? 0.0f : std::max(11.0f, f_.largura(nomeTecla) + 6.0f) + 4.0f;
    const float l = lt + lk + 14.0f;
    if (direita) x -= l;
    r.retangulo({x, y}, {l, 14}, {0.090f, 0.067f, 0.055f, 0.86f * alfa});
    lado.a *= alfa;
    r.retangulo({x, y}, {2, 14}, lado);
    f_.desenhar(r, texto, {x + 7, y + 3}, cor::texto * glm::vec4(1, 1, 1, alfa));
    if (!nomeTecla.empty()) tecla(r, {x + 7 + lt + 4, y + 1}, nomeTecla);
    return l;
}

bool Hud::retrato(ke::Renderer2D& r, const std::string& nome, glm::vec2 p, float lado) {
    const ke::Texture* t = rec_.textura("Assets/UI/retratos/" + nome + ".png");
    if (!t) return false;
    r.retangulo(p - 2.0f, glm::vec2(lado + 4), cor::carvao);
    r.contorno(p - 1.0f, glm::vec2(lado + 2), cor::borda);
    r.quad(*t, p, glm::vec2(lado), {0, 0, 1, 1});
    return true;
}

bool Hud::cena(ke::Renderer2D& r, const std::string& nome, glm::vec2 p, glm::vec2 tam, float alfa) {
    const ke::Texture* t = rec_.textura("Assets/UI/cenas/" + nome + ".png");
    if (!t) return false;
    const glm::vec2 parte = glm::min(tam * 2.0f / glm::vec2(t->largura(), t->altura()), glm::vec2(1.0f)), o = (glm::vec2(1.0f) - parte) * 0.5f;
    const glm::vec4 a{1, 1, 1, alfa};
    r.retangulo(p - 2.0f, tam + 4.0f, cor::carvao * a);
    r.contorno(p - 1.0f, tam + 2.0f, cor::borda * a);
    r.quad(*t, p, tam, {o.x, o.y, o.x + parte.x, o.y + parte.y}, a);
    return true;
}

bool Hud::item(ke::Renderer2D& r, const std::string& id, glm::vec2 p) {
    const ke::Texture* t = rec_.textura("Assets/UI/itens/" + id + ".png");
    if (!t) return false;
    r.quad(*t, p, glm::vec2(t->largura(), t->altura()) * 0.5f, {0, 0, 1, 1});
    return true;
}

void Hud::colunaCena(ke::Renderer2D& r, const std::string& nome, glm::vec2 p, const std::string& texto) {
    if (cena(r, nome, p, {232, 131})) p.y += 141;
    for (const auto& l : quebrarLinhas(f_, texto, 232)) f_.desenhar(r, l, p, cor::texto), p.y += 11;
}

std::string Hud::retratoDe(const World& w, const Membro& m) const {
    if (!m.npc.empty()) return m.npc;
    if (!m.faccao.empty()) return "conjuge_" + m.faccao;
    const bool ela = w.mulher(m);
    if (!m.adulto) return ela ? "menina" : "menino";
    if (m.id == w.linhagem.atual && w.diasDeReinado() >= dados_.linhagem.reinadoVelho) return ela ? "rainha_velha" : "rei_velho";
    // 1.37: o manto verde é de quem reina ou reinou; os outros da família vestem azul ou vinho
    if (m.reinou == 0) return std::string(ela ? "heroina" : "principe") + (m.id % 2 ? "_azul" : "_vinho");
    return ela ? "heroina" : m.reinou == 1 ? "heroi" : "principe";
}

bool Hud::barraEmbaixo(const World& w) const {
    if (w.emBatalha()) return true;
    for (auto [e, i] : w.reg.view<const Inimigo>().each())
        if (i.perseguindo && dados_.inimigos.at(i.tipo).chefe) return true;
    return false;
}

void Hud::desenhar(ke::Renderer2D& r, const World& w, float tempo) {
    dicas_.clear();
    const ResumoReino rr = w.resumo();

    // 1.30: a viga dos recursos, com o brasão da linhagem pendurado na ponta
    const int linhas = mostraCristal(w) ? 5 : 4;
    const std::string povo = std::format("{}/{}", w.estado.populacao, rr.populacaoMax);
    float larg = 34.0f + f_.largura("Povo") + 4 + f_.largura(povo);
    for (int i = 0; i < linhas; ++i) larg += 21.0f + f_.largura(std::to_string(w.inventario.quantidade(ORDEM_RECURSOS[i])));
    desenharPainel(r, {28, 8}, {larg, 17});
    float x = 54.0f;
    for (int i = 0; i < linhas; ++i) {
        const std::string id = ORDEM_RECURSOS[i];
        const float p = pulso_.contains(id) ? pulso_[id] : 0.0f;
        const auto it = dados_.recursos.find(id);
        const std::string n = std::to_string(w.inventario.quantidade(id));
        r.sprite(rec_.regiao(it != dados_.recursos.end() ? it->second.icone : "icone_" + id), {x, 11 - std::round(p * 5)});
        f_.desenhar(r, n, {x + 13, 13}, p > 0 ? cor::ouro : cor::texto);
        // Fase 20: o que entra por dia e o preço no mercado
        std::string d = dados_.nomeRecurso(id) + ": " + n + ".";
        if (id == "madeira") d += std::format(" Por dia: {:+}.", rr.madeiraDia);
        if (id == "pedra") d += std::format(" Por dia: {:+}.", rr.pedraDia);
        if (id == "ouro") d += std::format(" Por dia: {:+} (impostos {}, obras {}).", rr.impostos + rr.ouroProducao, rr.impostos, rr.ouroProducao);
        if (id == "comida")
            d += std::format(" Por dia: {:+} (produz {}, o povo come {}). Cabem {} no celeiro.", rr.comidaProduzida - rr.comidaConsumida, rr.comidaProduzida,
                             rr.comidaConsumida, rr.capacidadeCeleiro);
        if (w.nivelMercado() > 0 && dados_.mercado.bem(id)) d += std::format(" No mercado: {:.1f} a unidade hoje.", w.precoHoje(id));
        const float l = 21.0f + f_.largura(n);
        areaDica({x - 3, 8}, {l, 17}, d);
        x += l;
    }
    {
        const glm::vec4 c = w.estado.felicidade >= 50 ? cor::bom : w.estado.felicidade < 25 ? cor::ruim : cor::texto;
        f_.desenhar(r, "Povo", {x, 13}, cor::apagado);
        const float lp = static_cast<float>(f_.largura("Povo")) + 4;
        f_.desenhar(r, povo, {x + lp, 13}, c);
        areaDica({x - 3, 8}, {lp + f_.largura(povo) + 6, 17},
                 std::format("Povo: {} de {} lugares. Felicidade {:.0f} (caminha para {:.0f}). Segurança {}.", w.estado.populacao, rr.populacaoMax,
                             w.estado.felicidade, rr.felicidadeAlvo, rr.seguranca));
    }
    desenharEscudo(r, rec_, w.dadosCastelo(), w.brasao, {6, 4}, 2.0f);
    areaDica({6, 4}, {44, 52}, std::format("{}. {}", w.nomeTitulo(), textoBrasao(w.dadosCastelo(), w.brasao)));

    // O tempo do reino (canto superior direito): data, era e hora
    const std::string era = w.coroaEterna() ? "Coroa Eterna" : nomeEra(w.reino.eraAtual());  // 1.18: a Quinta Era
    const std::string data = w.relogio.textoData(), hora = w.relogio.textoHora();
    const float ld = static_cast<float>(f_.largura(data)), le = static_cast<float>(f_.largura(era)), l = ld + le + 24.0f + 44.0f;
    desenharPainel(r, {630 - l, 8}, {l, 17});
    f_.desenhar(r, data, {630 - l + 8, 13}, cor::texto);
    f_.desenhar(r, era, {630 - l + 8 + ld + 14, 13}, cor::ouro);
    f_.desenhar(r, hora, {622.0f - f_.largura(hora), 13}, w.relogio.escuridao() > 0.5f ? glm::vec4(0.6f, 0.75f, 1.0f, 1) : cor::texto);
    areaDica({630 - l, 8}, {l, 17},
             std::format("{}, {}. Era: {} (desenvolvimento {}). Você é {}: o título vem das conquistas (Crônicas).", w.estacaoAtual().nome, data, era,
                         w.reino.desenvolvimento(), w.nomeTitulo()));

    dicasDoHud_ = dicas_.size();
    acertarRelogio(w.relogio);
    if (painel_) return;  // com um painel aberto, só o topo fica: o resto viraria pedaço de texto cortado atrás dele

    // Fitas embaixo da data: o que pede atenção primeiro
    float yFita = 31.0f;
    auto avisoFixo = [&](const std::string& t, glm::vec4 c, const std::string& k = "") { fita(r, 632, yFita, t, c, true, k), yFita += 17.0f; };
    const float pulso = 0.75f + 0.25f * std::sin(tempo * 4.0f);
    if (w.emBatalha()) avisoFixo("Batalha no portão!", cor::ruim * glm::vec4(1, 1, 1, pulso));
    else if (w.hordaDia > 0) {  // fase 13: contagem regressiva
        const int faltam = w.hordaDia - w.relogio.dia;
        avisoFixo(faltam <= 0 ? std::format("Horda esta noite ({}:00)", dados_.defesa.hora) : std::format("Horda em {} dia{}", faltam, faltam > 1 ? "s" : ""),
                  cor::ruim * glm::vec4(1, 1, 1, pulso));
    }
    if (w.decisaoAtual()) avisoFixo("O conselho espera sua decisão", cor::ouro * glm::vec4(1, 1, 1, pulso), teclaConselho_);  // fase 12
    if (w.festivalHoje()) avisoFixo("Hoje: " + dados_.estacoes.festival.nome, cor::ouro);  // fase 10
    else if (const EventoDef* ev = w.eventoHoje()) avisoFixo("Esta noite: " + ev->nome, ev->id == "lua_sangue" ? cor::ruim : cor::ouro);
    if (!w.expedicao.destino.empty()) {  // fase 14
        const int faltam = w.expedicao.volta - w.relogio.dia;
        avisoFixo(faltam <= 1 ? "A expedição volta amanhã" : std::format("A expedição volta em {} dias", faltam), cor::apagado);
    }
    if (w.tempoAqui().id != "limpo") avisoFixo("Tempo: " + w.tempoAqui().nome, {0.56f, 0.71f, 0.92f, 1});  // fase 18

    // Teclas (canto inferior direito); nos primeiros segundos entram também as do herói. As do reino servem de botão
    {
        struct Item {
            std::string tecla, nome;
            int id;
        };
        std::vector<Item> itens;
        if (tempoDica_ > 0.0f) itens = {{"WASD", "Andar", -1}, {"E", "Interagir", -1}, {"Clique", "Atacar", -1}};
        itens.push_back({teclaObras_, "Obras", ID_OBRAS});
        itens.push_back({teclaLivro_, "Livro", ID_LIVRO});
        itens.push_back({teclaAvisos_, "Avisos", ID_AVISOS});
        itens.push_back({"Esc", "Menu", -1});
        float lt = 6.0f;
        auto largura = [&](const Item& i) { return std::max(11.0f, f_.largura(i.tecla) + 6.0f) + 4.0f + f_.largura(i.nome) + 9.0f; };
        for (const Item& i : itens) lt += largura(i);
        float xt = 632.0f - lt;
        r.retangulo({xt, 335}, {lt, 17}, {0.090f, 0.067f, 0.055f, 0.86f});
        xt += 7.0f;
        for (const Item& i : itens) {
            const float lk = tecla(r, {xt, 337}, i.tecla);
            f_.desenhar(r, i.nome, {xt + lk + 4, 339}, cor::texto);
            if (i.id >= 0) cliques.area({xt - 3, 335}, {largura(i) - 2, 17}, i.id);
            if (i.id == ID_LIVRO)
                areaDica({xt - 3, 335}, {largura(i) - 2, 17},
                         "Livro do Reino (" + teclaLivro_ + "): reino, mercado, terras, conselho, povo, vizinhos, família, diário, crônicas e avisos.");
            xt += largura(i);
        }
    }
    dicasDoHud_ = dicas_.size();
    desenharAvisos(r, barraEmbaixo(w) ? 270.0f : 338.0f);  // a barra do chefe e a da batalha ficam embaixo, no meio
}

void Hud::definirPainel(bool aberto) {
    if (aberto && !painel_)
        for (Aviso& a : avisos_) a.antigo = true;
    painel_ = aberto;
}

// Avisos: no canto de baixo, à esquerda, o mais novo embaixo (fase 17: o meio da tela fica para o herói).
// Com um painel aberto, só os que nasceram depois dele ("Faltam recursos"), por cima
void Hud::desenharAvisos(ke::Renderer2D& r, float yAviso) {
    size_t k = 0;
    for (size_t i = avisos_.size(); i-- > 0;) {
        const Aviso& a = avisos_[i];
        if (painel_ && a.antigo) continue;
        const float alfa = std::min(1.0f, a.vida * 2.0f);
        if (escalaTexto_ == 1) {
            fita(r, 8, yAviso, caber(f_, a.texto, 400), a.cor, false, "", alfa);
            yAviso -= 16;
            continue;
        }
        // Fase 20: texto grande (letra em dobro, quebrada em linhas), no máximo os três mais novos
        if (k++ >= 3) break;
        const auto ls = quebrarLinhas(f_, a.texto, 150);
        for (size_t j = ls.size(); j-- > 0;) {
            const float lt = static_cast<float>(f_.largura(ls[j], 2));
            r.retangulo({8, yAviso - 4}, {lt + 15, 18}, {0.090f, 0.067f, 0.055f, 0.86f * alfa});
            r.retangulo({8, yAviso - 4}, {2, 18}, a.cor * glm::vec4(1, 1, 1, alfa));
            f_.desenhar(r, ls[j], {16, yAviso - 1}, cor::texto * glm::vec4(1, 1, 1, alfa), true, 2);
            yAviso -= 18;
        }
        yAviso -= 2;
    }
}
void Hud::painelConstrucao(ke::Renderer2D& r, const World& w, const std::string& id, const std::vector<std::string>& opcoes, int sel,
                           float tempo) {
    const BuildingData* b = w.reino.construcao(id);
    const BuildingDef* d = b ? w.def(*b) : nullptr;
    if (!b || !d) return;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const NivelConstrucao* atual = d->nivel(b->level);
    const ResultadoMelhoria m = avaliarMelhoria(*b, *d, w.inventario);
    const int larguraTexto = 300;
    auto descAtual = quebrarLinhas(f_, atual ? atual->descricao : "", larguraTexto);
    // Monumento: a inscrição conta a história real desta campanha
    if (d->monumento && b->constructed) {
        descAtual.push_back("");
        for (const auto& linha : w.inscricao(*b))
            for (const auto& l : quebrarLinhas(f_, linha, larguraTexto)) descAtual.push_back(l);
    }
    const auto descProx = quebrarLinhas(f_, m.proximo ? m.proximo->descricao : "", larguraTexto);
    const std::string falta = w.requisitoProximoNivel(*b);  // fase 16: nível que espera uma era
    // A altura do painel acompanha o texto
    const float alt = (d->monumento ? 56.0f : 70.0f) + (descAtual.size() + descProx.size()) * 11.0f +
                      (m.proximo ? m.custo.size() * 12.0f + 26.0f : 14.0f) + opcoes.size() * 13.0f + (falta.empty() ? 0.0f : 13.0f);
    const glm::vec2 s{328, alt}, p{320 - s.x / 2, std::floor(180 - alt / 2)};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, b->name, {320, p.y + 12}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, std::format("Nível {} de {}", b->level, d->nivelMax()), {320, p.y + 24}, cor::apagado);
    float y = p.y + 38;
    for (const auto& l : descAtual) f_.desenharCentralizado(r, l, {320, y}, cor::texto), y += 11;
    r.retangulo({p.x + 12, y}, {s.x - 24, 1}, cor::borda);
    y += 12;

    // Opções (W/S + E), sempre no pé do painel
    auto desenharOpcoes = [&] {
        const float y0 = p.y + s.y - 8.0f - opcoes.size() * 13.0f;
        for (size_t i = 0; i < opcoes.size(); ++i) {
            const bool s1 = static_cast<int>(i) == sel;
            const float yy = y0 + i * 13.0f + 6.0f;
            const bool indisponivel = opcoes[i] == "Reconstruir" && (!m.possivel || !falta.empty());
            if (s1) r.retangulo({p.x + 90, yy - 6}, {s.x - 180, 12}, {0.45f, 0.36f, 0.22f, 0.45f});
            cliques.area({p.x + 40, yy - 6}, {s.x - 80, 13}, static_cast<int>(i));
            const float brilho = s1 ? 0.85f + 0.15f * std::sin(tempo * 4.0f) : 1.0f;
            glm::vec4 c = indisponivel ? cor::apagado : s1 ? cor::ouro * glm::vec4(brilho, brilho, brilho, 1) : cor::texto;
            f_.desenharCentralizado(r, indisponivel ? opcoes[i] + (falta.empty() ? " (faltam recursos)" : " (ainda não)") : opcoes[i], {320, yy}, c);
        }
    };
    if (!m.proximo) {
        if (!d->monumento) f_.desenharCentralizado(r, "A construção chegou ao nível máximo.", {320, y + 4}, cor::texto);
        desenharOpcoes();
        return;
    }
    f_.desenharCentralizado(r, "Próximo: " + m.proximo->nome, {320, y}, cor::texto);
    y += 12;
    for (const auto& l : descProx) f_.desenharCentralizado(r, l, {320, y}, cor::apagado), y += 11;
    if (!falta.empty()) f_.desenharCentralizado(r, falta, {320, y + 2}, cor::ruim), y += 13;
    y += 8;
    std::vector<std::string> ids;
    for (const char* recurso : ORDEM_RECURSOS)
        if (m.custo.contains(recurso)) ids.push_back(recurso);
    for (const auto& [rid, q] : m.custo)
        if (std::ranges::find(ids, rid) == ids.end()) ids.push_back(rid);
    for (const auto& rid : ids) {
        const int q = m.custo.at(rid);
        const int tem = w.inventario.quantidade(rid);
        const bool ok = tem >= q;
        const auto it = dados_.recursos.find(rid);
        r.sprite(rec_.regiao(it != dados_.recursos.end() ? it->second.icone : "icone_" + rid), {320 - 64, y - 5});
        f_.desenhar(r, dados_.nomeRecurso(rid), {320 - 50, y - 4}, cor::texto);
        const std::string n = std::format("{}/{}", tem, q);
        f_.desenhar(r, n, {320.0f + 64 - f_.largura(n), y - 4}, ok ? cor::bom : cor::ruim);
        y += 12;
    }
    desenharOpcoes();
}

int Hud::tamanhoUtf8(const std::string& s) { return static_cast<int>(ke::decodificarUtf8(s).size()); }

void Hud::custoEmLinha(ke::Renderer2D& r, const Custo& c, const Inventory& inv, glm::vec2 pos) {
    // Recursos na ordem do painel e, depois, os itens da vida cotidiana (nabo, ovo, peixe...)
    std::vector<std::string> ordem(std::begin(ORDEM_RECURSOS), std::end(ORDEM_RECURSOS));
    for (const auto& [id, q] : c)
        if (std::ranges::find(ordem, id) == ordem.end()) ordem.push_back(id);
    for (const std::string& rid : ordem) {
        const auto it = c.find(rid);
        if (it == c.end()) continue;
        const auto def = dados_.recursos.find(rid);
        r.sprite(rec_.regiao(def != dados_.recursos.end() ? def->second.icone : std::string("icone_") + rid), pos - glm::vec2(0, 1));
        const std::string n = std::to_string(it->second);
        f_.desenhar(r, n, pos + glm::vec2(12, 0), inv.quantidade(rid) >= it->second ? cor::texto : cor::ruim);
        pos.x += 16.0f + f_.largura(n) + 6.0f;
    }
}

void Hud::barra(ke::Renderer2D& r, glm::vec2 p, float l, float fr, glm::vec4 c) {
    r.retangulo(p, {l, 6}, {0.12f, 0.1f, 0.09f, 1});
    r.retangulo(p + 1.0f, {(l - 2) * std::clamp(fr, 0.0f, 1.0f), 4}, c);
    r.contorno(p, {l, 6}, {0.3f, 0.25f, 0.18f, 1});
}

// O que uma obra dá, na língua do jogador (os efeitos internos, como nivel_guilda, ficam de fora)
static std::vector<std::string> efeitosDaObra(const NivelConstrucao& n) {
    static const std::pair<const char*, const char*> NOMES[] = {{"populacao_max", "moradores"},   {"felicidade", "felicidade"}, {"seguranca", "segurança"},
                                                                {"comida_dia", "comida por dia"}, {"ouro_dia", "ouro por dia"}, {"soldados", "soldados"},
                                                                {"dano_torre", "dano por flecha"}, {"animais", "animais"}};
    std::vector<std::string> v;
    for (const auto& [id, nome] : NOMES)
        if (const float x = n.efeito(id); x != 0.0f) v.push_back(std::format("{:+.0f} {}", x, nome));
    return v;
}

void Hud::menuObras(ke::Renderer2D& r, const World& w, const std::vector<std::string>& defs, int sel) {
    r.retangulo({0, 0}, {640, 360}, {0.05f, 0.03f, 0.02f, 0.5f});
    // 1.30: uma grade com o desenho de cada obra e, à direita, os detalhes da escolhida
    const int linhas = (static_cast<int>(defs.size()) + COLUNAS_OBRAS - 1) / COLUNAS_OBRAS;
    const glm::vec2 s{556, std::max(246.0f, 48.0f + linhas * 60.0f)}, p{42, std::floor(174 - s.y / 2)};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenhar(r, "Obras do reino", p + glm::vec2(14, 12), cor::ouro, true, 3);
    float x = p.x + s.x - 14;
    for (const char* id : {"ouro", "pedra", "madeira"}) {
        const std::string n = std::to_string(w.inventario.quantidade(id));
        x -= static_cast<float>(f_.largura(n));
        f_.desenhar(r, n, {x, p.y + 15}, cor::texto);
        x -= 13;
        r.sprite(rec_.regiao("icone_" + std::string(id)), {x, p.y + 13});
        x -= 9;
    }
    // Desenho da obra encolhido para caber, apoiado na linha de baixo
    auto desenho = [&](const BuildingDef& d, glm::vec2 pe, glm::vec2 max, glm::vec4 c) {
        const ke::SpriteRegion& sp = rec_.regiao(d.aparencia + "_n1");
        if (!sp.textura) return;
        const glm::vec2 t(sp.tamanho);
        const glm::vec2 tam = glm::floor(t * std::min({1.0f, max.x / t.x, max.y / t.y}));
        r.quad(*sp.textura, {std::floor(pe.x - tam.x / 2), pe.y - tam.y}, tam, sp.uv, c);
    };
    const glm::vec4 fundo{0.047f, 0.031f, 0.024f, 0.42f};
    for (size_t i = 0; i < defs.size(); ++i) {
        const BuildingDef& d = dados_.construcoes.at(defs[i]);
        const glm::vec2 c = p + glm::vec2(12 + static_cast<int>(i % COLUNAS_OBRAS) * 73, 38 + static_cast<int>(i / COLUNAS_OBRAS) * 60), t{69, 56};
        const bool s1 = static_cast<int>(i) == sel;
        const bool fora = !w.monumentoLiberado(d) || (d.limite > 0 && w.contarConstrucoes(d.id) >= d.limite);
        r.retangulo(c, t, s1 ? glm::vec4{0.30f, 0.21f, 0.13f, 1} : fundo);
        r.contorno(c, t, s1 ? cor::ouro : glm::vec4{0.275f, 0.204f, 0.165f, 1});
        cliques.area(c, t, static_cast<int>(i));
        const auto nome = quebrarLinhas(f_, d.nivel(1)->nome, static_cast<int>(t.x) - 4);
        const float yNome = c.y + t.y - 3 - nome.size() * 9.0f;
        desenho(d, {c.x + t.x / 2, yNome - 1}, {58, yNome - c.y - 5}, fora ? glm::vec4{0.32f, 0.30f, 0.30f, 1} : glm::vec4(1.0f));
        for (size_t k = 0; k < nome.size(); ++k)
            f_.desenharCentralizado(r, nome[k], {c.x + t.x / 2, yNome + 4.5f + k * 9.0f}, fora ? cor::apagado : s1 ? cor::ouro : cor::texto);
    }
    // Detalhes da escolhida
    const BuildingDef& d = dados_.construcoes.at(defs[sel]);
    const NivelConstrucao& n1 = *d.nivel(1);
    const glm::vec2 q = p + glm::vec2(385, 38), t{s.x - 397, s.y - 50};
    const float meio = q.x + t.x / 2, xt = q.x + 10;
    const int lt = static_cast<int>(t.x) - 20;
    r.retangulo(q, t, fundo);
    desenho(d, {meio, q.y + 64}, {140, 58}, glm::vec4(1.0f));
    float y = q.y + 70;
    for (const auto& l : quebrarLinhas(f_, n1.nome, lt / 2)) f_.desenhar(r, l, {xt, y}, cor::ouro, true, 2), y += 14;
    y += 2;
    for (const auto& l : quebrarLinhas(f_, n1.descricao, lt)) f_.desenhar(r, l, {xt, y}, cor::texto), y += 11;
    y += 4;
    for (const auto& e : efeitosDaObra(n1)) f_.desenhar(r, e, {xt, y}, cor::bom), y += 11;
    const int tem = w.contarConstrucoes(d.id);
    const bool esgotada = d.limite > 0 && tem >= d.limite, bloqueada = !w.monumentoLiberado(d), paga = w.inventario.tem(n1.custo);
    const glm::vec2 b{xt, q.y + t.y - 28}, bt{t.x - 20, 20};
    if (bloqueada || esgotada) {
        const auto ls = quebrarLinhas(f_, bloqueada ? d.requerTexto : "O reino já tem o máximo desta construção.", lt);
        float yb = q.y + t.y - 8 - ls.size() * 11.0f;
        for (const auto& l : ls) f_.desenhar(r, l, {xt, yb}, bloqueada ? cor::ruim : cor::apagado), yb += 11;
    } else {
        custoEmLinha(r, n1.custo, w.inventario, {xt, b.y - 14});
        const std::string qtd = d.limite > 0 ? std::format("{} de {}", tem, d.limite) : std::format("{} no reino", tem);
        f_.desenhar(r, qtd, {q.x + t.x - 10 - f_.largura(qtd), b.y - 14}, cor::apagado);
        r.retangulo(b, bt, paga ? glm::vec4{0.42f, 0.29f, 0.15f, 1} : glm::vec4{0.20f, 0.15f, 0.12f, 1});
        r.contorno(b, bt, paga ? cor::ouro : cor::borda);
        const std::string acao = paga ? "Escolher o lugar" : "Faltam recursos";
        const float la = f_.largura(acao) + (paga ? 16.0f : 0.0f), xa = std::floor(meio - la / 2);
        f_.desenhar(r, acao, {xa, b.y + 6}, paga ? cor::texto : cor::apagado);
        if (paga) tecla(r, {xa + f_.largura(acao) + 5, b.y + 4}, "E");
        cliques.area(b, bt, sel);
    }
    const float yr = p.y + s.y + 9;
    r.retangulo({252, yr - 3}, {136, 17}, {0.090f, 0.067f, 0.055f, 0.86f});
    float xr = 259;
    xr += tecla(r, {xr, yr - 1}, "WASD") + 4;
    f_.desenhar(r, "Escolher", {xr, yr + 1}, cor::texto);
    xr += f_.largura("Escolher") + 10;
    xr += tecla(r, {xr, yr - 1}, "Esc") + 4;
    f_.desenhar(r, "Fechar", {xr, yr + 1}, cor::texto);
    cliques.area({320, yr - 3}, {68, 17}, Cliques::FECHAR);
}
void Hud::dicaColocacao(ke::Renderer2D& r, const std::string& nome, bool valido, const std::string& motivo) {
    const std::string l1 = "Construir: " + nome;
    const std::string l2 = valido ? "E ou clique confirmar   Esc cancelar   (ande para escolher o lugar)" : motivo;
    const float l = static_cast<float>(std::max(f_.largura(l1), f_.largura(l2))) + 16;
    desenharPainel(r, {320 - l / 2, 300}, {l, 30});
    f_.desenharCentralizado(r, l1, {320, 309}, cor::ouro);
    f_.desenharCentralizado(r, l2, {320, 321}, valido ? cor::texto : cor::ruim);
    marcaSimNao(r, {320 - l / 2 + 6, 320}, valido);  // fase 20: ✓/✗ além da cor
}

void Hud::painelReino(ke::Renderer2D& r, const World& w) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const ResumoReino rr = w.resumo();
    const glm::vec2 p{120, 36}, s{400, 288};  // largo o bastante para os dois escudos não tocarem no subtítulo
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Reino de Valdren", {320, p.y + 12}, cor::ouro, true, 2);
    // Fase 16: o brasão da linhagem nos dois cantos de cima
    desenharEscudo(r, rec_, w.dadosCastelo(), w.brasao, {p.x + 8, p.y + 6});
    desenharEscudo(r, rec_, w.dadosCastelo(), w.brasao, {p.x + s.x - 30, p.y + 6});
    f_.desenharCentralizado(r, std::string(nomeEra(w.reino.eraAtual())) + "  -  " + w.nomeTitulo(), {320, p.y + 24}, cor::apagado);
    float y = p.y + 42;
    const float xR = p.x + 16, xV = p.x + 150;
    auto linha = [&](const std::string& rot, const std::string& val, glm::vec4 c = cor::texto) {
        f_.desenhar(r, rot, {xR, y}, cor::apagado);
        f_.desenhar(r, val, {xV, y}, c);
        y += 13;
    };
    linha("População", std::format("{} de {} (moradias)", w.estado.populacao, rr.populacaoMax));
    f_.desenhar(r, "Felicidade", {xR, y}, cor::apagado);
    const glm::vec4 cf = w.estado.felicidade >= 50 ? cor::bom : w.estado.felicidade < 25 ? cor::ruim : cor::ouro;
    barra(r, {xV, y + 1}, 100, w.estado.felicidade / 100.0f, cf);
    f_.desenhar(r, std::format("{:.0f} -> {:.0f}", w.estado.felicidade, rr.felicidadeAlvo), {xV + 108, y}, cor::texto);
    y += 13;
    linha("Segurança", std::to_string(rr.seguranca), rr.seguranca >= w.estado.populacao ? cor::bom : cor::texto);
    // Fase 13: portão e a próxima horda numa linha só
    {
        const int max = w.portaoVidaMax();
        std::string def = max > 0 ? std::format("portão {}/{}", w.portaoVida, max) : "muralha em ruínas";
        if (w.hordaDia > 0) def += std::format(", horda em {} dia(s)", std::max(0, w.hordaDia - w.relogio.dia));
        linha("Defesa", def, max > 0 && w.portaoVida == max ? cor::texto : cor::ruim);
    }
    const int saldo = rr.comidaProduzida - rr.comidaConsumida;
    linha("Comida", std::format("{} guardada, {:+} por dia", w.inventario.quantidade("comida"), saldo), saldo < 0 ? cor::ruim : cor::bom);
    linha("Ouro por dia", std::format("{} impostos + {} construções", rr.impostos, rr.ouroProducao));
    y += 4;
    f_.desenhar(r, "Impostos", {xR, y}, cor::apagado);
    const std::string imposto = std::string("< ") + nomeImposto(w.estado.imposto) + " >";
    f_.desenhar(r, imposto, {xV, y}, cor::ouro);
    // As setas também se clicam (200 = menos, 201 = mais)
    cliques.area({xV - 4, y - 3}, {14, 13}, 200);
    cliques.area({xV + f_.largura(imposto) - 10.0f, y - 3}, {14, 13}, 201);
    static const char* efeito[] = {"1 ouro/morador, +10 feliz", "2 ouro/morador", "3 ouro/morador, -12 feliz"};
    y += 11;
    f_.desenhar(r, efeito[static_cast<int>(w.estado.imposto)], {xV, y}, cor::apagado);
    y += 17;
    // Fase 10: o efeito da estação na noite do reino
    const EstacaoDef& est = w.estacaoAtual();
    f_.desenhar(r, "Estação", {xR, y}, cor::apagado);
    f_.desenhar(r, est.nome, {xV, y}, est.id == "inverno" ? cor::ruim : cor::ouro);
    y += 11;
    for (const auto& l : quebrarLinhas(f_, est.resumo, static_cast<int>(s.x) - 150 - 14)) f_.desenhar(r, l, {xV, y}, cor::apagado), y += 10;
    y += 6;
    const int dev = w.reino.desenvolvimento();
    static const int limites[] = {8, 22, 40};
    const int era = static_cast<int>(w.reino.eraAlvo());
    if (era == 2 && dev >= limites[2] && !w.reino.magiaLiberta)
        linha("Desenvolvimento", std::format("{} (falta derrotar o Cavaleiro Caído)", dev), cor::ouro);
    else linha("Desenvolvimento", era < 3 ? std::format("{} (próxima era em {})", dev, limites[era]) : std::to_string(dev));
    y += 2;
    f_.desenhar(r, "Construções", {xR, y}, cor::apagado);
    std::string lista;
    int n = 0;
    for (const auto& b : w.reino.construcoes) {
        lista += (n++ ? ", " : "") + b.name + (b.constructed ? "" : " (obra)");
    }
    float yl = y;
    for (const auto& l : quebrarLinhas(f_, lista, static_cast<int>(s.x) - 150 - 14)) f_.desenhar(r, l, {xV, yl}, cor::texto), yl += 10;
    rodapeTeclas(r, "A/D ou < > mudar impostos   K ou Esc fechar", p.y + s.y - 12);
}

void Hud::combate(ke::Renderer2D& r, const World& w, float tempo) {
    const Jogador& j = w.jogador;
    // Vida do herói: aparece em região hostil ou quando ferido
    if (w.regiaoHostil() || j.vida < j.vidaMax) {
        const float fr = static_cast<float>(j.vida) / j.vidaMax;
        const glm::vec4 c = fr > 0.5f ? cor::bom : fr > 0.25f ? cor::ouro : cor::ruim;
        const float pulso = fr <= 0.25f ? 0.75f + 0.25f * std::sin(tempo * 10.0f) : 1.0f;
        r.sprite(rec_.regiao("coracao_cheio"), {55, 31});
        barra(r, {65, 31}, 76, fr, c * glm::vec4(pulso, pulso, pulso, 1));
        if ((w.inventario.quantidade("comida") >= 3 || w.temPrato()) && j.vida < j.vidaMax) {
            const float lk = tecla(r, {147, 29}, "H");
            f_.desenhar(r, "Comer", {151 + lk, 31}, cor::texto);
        }
    }
    if (painel_) return;
    // Coluna da esquerda, embaixo do brasão: o prato do dia, o próximo passo e as missões
    float yEsq = 62.0f;
    // Fase 15: o que o prato do dia ainda dá (até dormir)
    if (w.buffDano > 0 || w.buffDefesa > 0) {
        std::string b = "Bem alimentado:";
        if (w.buffDano > 0) b += std::format(" +{} dano", w.buffDano);
        if (w.buffDefesa > 0) b += std::format(" +{} defesa", w.buffDefesa);
        fita(r, 8, yEsq, b, cor::bom);
        yEsq += 17;
    }    // Chefe: barra grande no alto enquanto ele persegue
    for (auto [e, i] : w.reg.view<const Inimigo>().each()) {
        const InimigoDef& d = dados_.inimigos.at(i.tipo);
        if (!d.chefe || !i.perseguindo) continue;
        desenharPainel(r, {170, 298}, {300, 26});  // embaixo, longe dos avisos
        retrato(r, "mini/" + (d.aparencia.empty() ? i.tipo : d.aparencia), {130, 290}, 36);  // 1.31
        f_.desenharCentralizado(r, d.nome, {320, 306}, cor::ruim);
        barra(r, {180, 313}, 280, static_cast<float>(i.vida) / i.vidaMax, {0.75f, 0.15f, 0.2f, 1});
    }
    // Guia dos primeiros dias, logo acima das missões
    if (const std::string passo = w.proximoPasso(); !passo.empty()) {
        const float a = 0.75f + 0.25f * std::sin(tempo * 3.0f);
        fita(r, 8, yEsq, "Próximo passo: " + passo, cor::ouro * glm::vec4(1, 1, 1, a));
        yEsq += 17;
    }    // Fase 13: a batalha no portão (embaixo, como a barra de chefe)
    if (w.emBatalha()) {
        const int n = w.criaturasDaHorda();
        desenharPainel(r, {170, 298}, {300, 26});
        f_.desenharCentralizado(r, std::format("Batalha do Portão: {} criatura{}", n, n == 1 ? "" : "s"), {320, 306}, cor::ruim);
        const int max = w.portaoVidaMax();
        if (max > 0) barra(r, {180, 313}, 280, static_cast<float>(w.portaoVida) / max, {0.75f, 0.55f, 0.25f, 1});
        else f_.desenharCentralizado(r, "sem portão: elas vão direto para a praça", {320, 316}, cor::apagado);
    }
    // Missões ativas (até 3), na coluna da esquerda
    const auto ativas = w.missoesAtivas();
    for (size_t k = 0; k < ativas.size() && k < 3; ++k) {
        const MissaoDef& m = *ativas[k];
        const std::string prog = std::format("{}/{}", std::min(w.progressoMissao(m), m.objetivo.quantidade), m.objetivo.quantidade);
        const float l = fita(r, 8, yEsq, m.nome + "  " + prog, cor::borda);
        f_.desenhar(r, prog, {8 + l - 7 - f_.largura(prog), yEsq + 3}, cor::ouro);
        yEsq += 17;
    }
    if (!w.chamado.id.empty() && !w.chamado.cumprido) fita(r, 8, yEsq, "Chamado: " + w.objetivoDoChamado(), {0.45f, 0.7f, 1.0f, 1});  // 1.36
}

void Hud::lojaForja(ke::Renderer2D& r, const World& w, const std::vector<std::string>& itens, int sel) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const float alt = std::max(236.0f, 56.0f + itens.size() * 26.0f);
    const glm::vec2 p{20, std::floor(180 - alt / 2)}, s{600, alt};
    const float larg = 340.0f;  // 1.31: a lista; à direita, a forja e o item escolhido
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, std::format("Forja de Bram (nível {})", w.nivelForja()), {320, p.y + 12}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, std::format("Espada: {} de dano   Armadura: {} de defesa", w.danoArma(), w.defesaArmadura()), {320, p.y + 24},
                            cor::apagado);
    for (size_t i = 0; i < itens.size(); ++i) {
        const EquipDef& d = dados_.equipamentos.at(itens[i]);
        const float y = p.y + 40 + i * 26.0f;
        const bool s1 = static_cast<int>(i) == sel;
        const bool tem = w.equip.possuidos.contains(d.id);
        const bool bloqueado = w.nivelForja() < d.forja;
        if (s1) r.retangulo({p.x + 8, y - 3}, {larg - 8, 25}, {0.45f, 0.36f, 0.22f, 0.45f});
        item(r, d.id, {p.x + 12, y - 2});
        cliques.area({p.x + 8, y - 3}, {larg - 8, 25}, static_cast<int>(i));
        const std::string atributo = d.tipo == "arma" ? std::format("dano {}", d.dano) : std::format("defesa {}", d.defesa);
        f_.desenhar(r, d.nome, {p.x + 40, y}, tem || bloqueado ? cor::apagado : s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, atributo, {p.x + 184, y}, cor::texto);
        const std::string estado = tem ? "você já tem" : bloqueado ? std::format("forja nível {}", d.forja) : "";
        f_.desenhar(r, estado, {p.x + larg - 6 - f_.largura(estado), y + 11}, cor::apagado);
        if (!tem && !bloqueado) custoEmLinha(r, d.custo, w.inventario, {p.x + 40, y + 11});
    }
    const std::string desc = dados_.equipamentos.at(itens[sel]).descricao;
    colunaCena(r, "forja", {p.x + 356, p.y + 40}, desc);
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique forjar   Esc fechar", p.y + s.y + 14);
}

void Hud::diario(ke::Renderer2D& r, const World& w) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{90, 40}, s{460, 280};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, w.concorda("Diário {do Herdeiro|da Herdeira}"), {320, p.y + 12}, cor::ouro, true, 2);
    float y = p.y + 30;
    f_.desenhar(r, "Missões", {p.x + 14, y}, cor::ouro);
    y += 13;
    const auto ativas = w.missoesAtivas();
    if (ativas.empty()) f_.desenhar(r, "Nenhuma missão ativa. Converse com os moradores.", {p.x + 20, y}, cor::apagado), y += 12;
    for (const MissaoDef* m : ativas) {
        const int pr = std::min(w.progressoMissao(*m), m->objetivo.quantidade);
        f_.desenhar(r, std::format("{} ({}/{})", m->nome, pr, m->objetivo.quantidade), {p.x + 20, y}, cor::texto);
        y += 11;
        for (const auto& l : quebrarLinhas(f_, m->descricao, static_cast<int>(s.x) - 50)) f_.desenhar(r, l, {p.x + 30, y}, cor::apagado), y += 10;
        y += 3;
    }
    int concluidas = 0;
    for (const auto& [id, e] : w.missoes) concluidas += e.concluida;
    f_.desenhar(r, std::format("Cumpridas: {}", concluidas), {p.x + 20, y}, cor::bom);
    y += 18;
    f_.desenhar(r, "Equipamento", {p.x + 14, y}, cor::ouro);
    y += 13;
    const EquipDef& arma = dados_.equipamentos.at(w.equip.arma);
    const EquipDef& armadura = dados_.equipamentos.at(w.equip.armadura);
    f_.desenhar(r, std::format("{} (dano {})", arma.nome, arma.dano), {p.x + 20, y}, cor::texto);
    y += 11;
    f_.desenhar(r, std::format("{} (defesa {})", armadura.nome, armadura.defesa), {p.x + 20, y}, cor::texto);
    y += 18;
    f_.desenhar(r, "Criaturas derrotadas", {p.x + 14, y}, cor::ouro);
    y += 13;
    std::string abates;
    for (const auto& [tipo, n] : w.abates) abates += (abates.empty() ? "" : ",  ") + dados_.inimigos.at(tipo).nome + " " + std::to_string(n);
    f_.desenhar(r, abates.empty() ? "Nenhuma ainda." : abates, {p.x + 20, y}, abates.empty() ? cor::apagado : cor::texto);
    rodapeTeclas(r, "J ou clique atacar   H comer   L ou Esc fechar", p.y + s.y - 12);
}

void Hud::cronicas(ke::Renderer2D& r, const World& w, int aba, int rolagem, int selFragmento) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.55f});
    const glm::vec2 p{60, 24}, s{520, 312};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Crônicas de Valdren", {320, p.y + 12}, cor::ouro, true, 2);
    const TituloDef& t = w.titulo();
    const std::string sub = w.nomeTitulo() + ": " + w.concorda(t.descricao);
    f_.desenharCentralizado(r, f_.largura(sub) <= s.x - 24 ? sub : w.nomeTitulo(), {320, p.y + 25}, cor::apagado);
    // Abas
    const int total = static_cast<int>(dados_.lore.pistas.size());
    const std::string abas[2] = {"Crônicas", std::format("Fragmentos da Queda ({}/{})", w.pistasEncontradas(), total)};
    float xa = 320.0f - (f_.largura(abas[0]) + f_.largura(abas[1]) + 30) / 2.0f;
    for (int i = 0; i < 2; ++i) {
        const float la = static_cast<float>(f_.largura(abas[i]));
        if (i == aba) r.retangulo({xa - 5, p.y + 36}, {la + 10, 12}, {0.45f, 0.36f, 0.22f, 0.5f});
        cliques.area({xa - 5, p.y + 34}, {la + 10, 15}, 100 + i);  // abas: 100 e 101
        f_.desenhar(r, abas[i], {xa, p.y + 38}, i == aba ? cor::ouro : cor::apagado);
        xa += la + 30;
    }
    r.retangulo({p.x + 12, p.y + 52}, {s.x - 24, 1}, cor::borda);
    const int largura = static_cast<int>(s.x) - 60;
    float y = p.y + 60;
    const float fim = p.y + s.y - 22;
    if (aba == 0) {
        // Páginas em ordem, a partir da rolagem
        const auto& c = w.cronicas;
        for (int i = std::max(0, rolagem); i < static_cast<int>(c.size()); ++i) {
            const auto linhas = quebrarLinhas(f_, c[i].texto, largura - 70);
            // Fase 21: depois da primeira sucessão, as páginas se dividem por reinado
            const bool cabecalho = w.linhagem.reinado > 1 && (i == std::max(0, rolagem) || c[i].reinado != c[i - 1].reinado);
            if (y + 11.0f * linhas.size() + (cabecalho ? 13.0f : 0.0f) > fim) break;
            if (cabecalho) {
                const auto rei = std::ranges::find(w.linhagem.membros, c[i].reinado, &Membro::reinou);
                f_.desenhar(r, std::format("— {}º reinado: {} —", c[i].reinado, rei != w.linhagem.membros.end() ? rei->nome : std::string("?")),
                            {p.x + 20, y}, cor::ouro * glm::vec4(1, 1, 1, 0.85f));
                y += 13;
            }
            f_.desenhar(r, c[i].dia > 0 ? std::format("Dia {}", c[i].dia) : "Antes", {p.x + 20, y}, cor::ouro);
            for (const auto& l : linhas) f_.desenhar(r, l, {p.x + 90, y}, cor::texto), y += 11;
            y += 6;
        }
        if (c.empty()) f_.desenhar(r, "Nada foi escrito ainda.", {p.x + 20, y}, cor::apagado);
        rodapeTeclas(r, std::format("A/D abas   W/S ou roda folhear   C ou Esc fechar   ({} páginas)", c.size()), p.y + s.y - 14);
    } else {
        // Fragmentos: os achados podem ser relidos; os outros ficam em branco
        for (int i = 0; i < total; ++i) {
            const PistaDef& pd = dados_.lore.pistas[i];
            const bool achou = w.marcos.contains("pista:" + pd.id);
            const bool sel = i == selFragmento;
            if (sel) {  // 1.31: a cena do fragmento ao lado (o que falta mostra o livro em branco)
                r.retangulo({p.x + 14, y - 3}, {s.x - 284, 13}, {0.45f, 0.36f, 0.22f, 0.45f});
                cena(r, achou ? "pista_" + pd.id : "cronicas", {p.x + s.x - 256, p.y + 62}, {240, 135});
            }
            cliques.area({p.x + 14, y - 3}, {s.x - 284, 14}, i);
            f_.desenhar(r, achou ? caber(f_, pd.titulo, static_cast<int>(s.x) - 300) : "? ? ?", {p.x + 24, y}, achou ? (sel ? cor::ouro : cor::texto) : cor::apagado);
            y += 15;
        }
        y += 8;
        const bool completo = w.marcos.contains("misterio:primeiro_ato");
        const std::string nota = completo ? "Todas as peças reunidas. Mas para onde foi a Chama?"
                                          : "Procure no castelo, nos túmulos, na floresta... e escute os viajantes.";
        for (const auto& l : quebrarLinhas(f_, nota, largura)) f_.desenhar(r, l, {p.x + 24, y}, completo ? cor::ouro : cor::apagado), y += 11;
        rodapeTeclas(r, "A/D abas   W/S escolher   E ou clique ler   C ou Esc fechar", p.y + s.y - 14);
    }
}

void Hud::leitura(ke::Renderer2D& r, const PistaDef& pd) {
    if (const ke::Texture* t = pd.id.starts_with("coroa_") || pd.id.starts_with("era_") ? rec_.textura("Assets/UI/telas/" + pd.id + ".png") : nullptr) {
        // 1.31: o epílogo por cima da ilustração do final, em tela cheia
        std::vector<std::string> ls;
        for (const auto& paragrafo : pd.texto) {
            if (!ls.empty()) ls.push_back("");
            for (const auto& l : quebrarLinhas(f_, paragrafo, 500)) ls.push_back(l);
        }
        float alt = 58.0f;
        for (const auto& l : ls) alt += l.empty() ? 5.0f : 11.0f;
        const float topo = 360.0f - alt;
        r.quad(*t, {0, 0}, {640, 360}, {0, 0, 1, 1});
        for (int i = 0; i < 40; ++i) r.retangulo({0, topo - 40.0f + i}, {640, 1}, {0.03f, 0.02f, 0.02f, i / 40.0f * 0.82f});
        r.retangulo({0, topo}, {640, alt}, {0.03f, 0.02f, 0.02f, 0.82f});
        f_.desenharCentralizado(r, pd.titulo, {320, topo + 8}, cor::ouro, true, 3);
        float yl = topo + 28;
        for (const auto& l : ls) {
            if (!l.empty()) f_.desenharCentralizado(r, l, {320, yl}, cor::texto);
            yl += l.empty() ? 5.0f : 11.0f;
        }
        rodapeTeclas(r, "E fechar", 350);
        return;
    }
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.6f});
    const bool ilustrado = rec_.textura("Assets/UI/cenas/pista_" + pd.id + ".png") != nullptr;
    const int larg = ilustrado ? 296 : 360;
    std::vector<std::vector<std::string>> blocos;
    size_t linhas = 0;
    for (const auto& paragrafo : pd.texto) {
        blocos.push_back(quebrarLinhas(f_, paragrafo, larg));
        linhas += blocos.back().size();
    }
    const float alt = std::max(ilustrado ? 196.0f : 0.0f, 58.0f + linhas * 11.0f + blocos.size() * 7.0f);
    const glm::vec2 s{ilustrado ? 592.0f : 400.0f, alt}, p{320 - s.x / 2, std::floor(180 - alt / 2)};
    // Papel envelhecido em vez do painel de pedra
    r.retangulo(p, s, {0.32f, 0.27f, 0.2f, 1});
    r.retangulo(p + 3.0f, s - 6.0f, {0.86f, 0.79f, 0.64f, 1});
    r.contorno(p + 3.0f, s - 6.0f, {0.55f, 0.43f, 0.3f, 1});
    const glm::vec4 tinta{0.22f, 0.15f, 0.1f, 1};
    f_.desenharCentralizado(r, pd.titulo, {320, p.y + 16}, {0.45f, 0.18f, 0.12f, 1});
    float y = p.y + 34;
    const float xt = ilustrado ? p.x + 276 : p.x + 20;
    if (ilustrado) cena(r, "pista_" + pd.id, {p.x + 18, p.y + 34}, {240, 135});
    for (const auto& b : blocos) {
        for (const auto& l : b) f_.desenhar(r, l, {xt, y}, tinta), y += 11;
        y += 7;
    }
    f_.desenharCentralizado(r, "Guardado nas Crônicas (C)    E fechar", {320, p.y + s.y - 14}, {0.45f, 0.36f, 0.26f, 1});
}

void Hud::lojaMercador(ke::Renderer2D& r, const World& w, const NpcDef& npc, int sel) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const size_t extras = npc.visitante() ? 2 : 0;  // fase 20: vender ao mercador e encomendar
    const float alt = std::max(200.0f, 54.0f + (npc.loja.size() + extras) * 26.0f);
    const glm::vec2 p{20, std::floor(180 - alt / 2)}, s{600, alt};
    const float larg = 340.0f;
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Banca de " + npc.nome, {320, p.y + 12}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, std::format("Seu ouro: {}", w.inventario.quantidade("ouro")), {320, p.y + 24}, cor::apagado);
    for (size_t i = 0; i < npc.loja.size(); ++i) {
        const ItemLoja& it = npc.loja[i];
        const float y = p.y + 40 + i * 26.0f;
        const bool s1 = static_cast<int>(i) == sel;
        const bool esgotado = w.itemEsgotado(it);
        if (s1) r.retangulo({p.x + 8, y - 3}, {larg - 8, 25}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 3}, {larg - 8, 25}, static_cast<int>(i));
        f_.desenhar(r, it.nome, {p.x + 14, y}, esgotado ? cor::apagado : s1 ? cor::ouro : cor::texto);
        if (esgotado) f_.desenhar(r, "vendido", {p.x + 24, y + 11}, cor::apagado);
        else custoEmLinha(r, it.custo, w.inventario, {p.x + 24, y + 11});
    }
    static const char* extra[][2] = {{"Vender a ele", "colheita, peixe e pratos, pelo preço do dia"},
                                     {"Encomendar", "chega numa visita seguinte, já paga"}};
    for (size_t i = 0; i < extras; ++i) {
        const int k = static_cast<int>(npc.loja.size() + i);
        const float y = p.y + 40 + k * 26.0f;
        if (k == sel) r.retangulo({p.x + 8, y - 3}, {larg - 8, 25}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 3}, {larg - 8, 25}, k);
        f_.desenhar(r, extra[i][0], {p.x + 14, y}, k == sel ? cor::ouro : cor::texto);
        f_.desenhar(r, extra[i][1], {p.x + 24, y + 11}, cor::apagado);
    }
    colunaCena(r, "mercado", {p.x + 356, p.y + 40}, "");
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique comprar   Esc fechar", p.y + s.y + 14);
}

void Hud::relatorioManha(ke::Renderer2D& r, const World& w) {
    const RelatorioDia& rel = w.ultimoRelatorio;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.35f});
    std::vector<std::string> notas;
    for (const auto& n : rel.notas)
        for (const auto& l : quebrarLinhas(f_, n, 306)) notas.push_back(l);
    // 1.31: à esquerda, a cena do que a noite trouxe; os números e as notas à direita
    const float alt = std::max(206.0f, 92.0f + rel.variacoes.size() * 11.0f + notas.size() * 11.0f);
    const glm::vec2 p{20, std::floor(176 - alt / 2)}, s{600, alt};
    const float xl = p.x + 274, xf = p.x + s.x - 20, meio = (xl + xf) / 2;
    desenharPainel(r, p, s);
    f_.desenharCentralizado(r, "Relatório da manhã", {320, p.y + 12}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, w.relogio.textoData(), {320, p.y + 24}, cor::apagado);
    cena(r, rel.cena.empty() ? "manha" : rel.cena, {p.x + 16, p.y + 40}, {240, 135});
    float y = p.y + 40;
    for (const auto& [rid, v] : rel.variacoes) {
        // "madeira|Floresta Encantada": o que uma região rendeu
        const auto sep = rid.find('|');
        const std::string nome = rid == "ouro (desmaio)" ? "Ouro (desmaio)"
                                 : sep != std::string::npos ? dados_.nomeRecurso(rid.substr(0, sep)) + " (" + rid.substr(sep + 1) + ")"
                                                            : dados_.nomeRecurso(rid);
        f_.desenhar(r, nome, {xl, y}, cor::texto);
        const std::string val = std::format("{:+}", v);
        f_.desenhar(r, val, {xf - f_.largura(val), y}, v > 0 ? cor::bom : v < 0 ? cor::ruim : cor::apagado);
        y += 11;
    }
    y += 4;
    f_.desenhar(r, "Povo", {xl, y}, cor::texto);
    const std::string pv = std::format("{} -> {}", rel.populacaoAntes, rel.populacaoDepois);
    f_.desenhar(r, pv, {xf - f_.largura(pv), y}, rel.populacaoDepois > rel.populacaoAntes ? cor::bom : cor::texto);
    y += 11;
    f_.desenhar(r, "Felicidade", {xl, y}, cor::texto);
    const std::string fv = std::format("{:.0f} -> {:.0f}", rel.felicidadeAntes, rel.felicidadeDepois);
    f_.desenhar(r, fv, {xf - f_.largura(fv), y}, rel.felicidadeDepois >= rel.felicidadeAntes ? cor::bom : cor::ruim);
    y += 15;
    for (const auto& n : notas) f_.desenharCentralizado(r, n, {meio, y + 3}, cor::ouro), y += 11;
    rodapeTeclas(r, "E continuar", p.y + s.y - 11);
}

void Hud::caixaDialogo(ke::Renderer2D& r, const Conversa& c, int linha, int letras, float tempo) {
    const int esc = escalaTexto_ + 1;  // 1.30: a fala usa letra em dobro; no texto grande, o triplo
    const float passoLinha = 6.0f * esc + 2.0f;
    const float larguraFala = 440.0f;
    const auto linhasCheias = quebrarLinhas(f_, linha < static_cast<int>(c.falas.size()) ? c.falas[linha] : "", static_cast<int>(larguraFala) / esc);
    // A caixa cresce para cima quando a fala é comprida
    const glm::vec2 s{550, std::max(88.0f, 50.0f + linhasCheias.size() * passoLinha)}, p{45, 344 - s.y};
    desenharPainel(r, p, s);
    if (!retrato(r, c.npc, p + glm::vec2(11, 10), 68)) {  // sem retrato: cabeça e ombros do sprite, ampliados
        const ke::SpriteRegion& sp = rec_.regiao("npc_" + c.npc + "_baixo_0");
        if (sp.textura) {
            const float vMeio = sp.uv.y + (sp.uv.w - sp.uv.y) * (15.0f / 24.0f);
            r.retangulo(p + glm::vec2(11, 10), {68, 68}, cor::carvao);
            r.quad(*sp.textura, p + glm::vec2(13, 14), {64, 60}, {sp.uv.x, sp.uv.y, sp.uv.z, vMeio});
        }
    }
    f_.desenhar(r, c.nome, p + glm::vec2(92, 9), cor::ouro, true, 2);
    f_.desenhar(r, c.profissao, p + glm::vec2(92.0f + f_.largura(c.nome, 2) + 7, 14), cor::apagado);
    // Amizade: 10 corações
    const ke::SpriteRegion& cheio = rec_.regiao("coracao_cheio");
    const ke::SpriteRegion& vazio = rec_.regiao("coracao_vazio");
    for (int i = 0; i < 10; ++i) r.sprite(i < c.coracoes ? cheio : vazio, p + glm::vec2(s.x - 92 + i * 8, 12));
    if (c.ganhouAmizade && linha == 0) f_.desenhar(r, "+ amizade", p + glm::vec2(s.x - 98 - f_.largura("+ amizade"), 12), cor::bom);
    // Fase 15: presente que o herdeiro pode dar (F ou clique)
    if (!c.presente.empty()) {
        const std::string t = "Dar " + minusculo(dados_.nomeRecurso(c.presente));
        const glm::vec2 pt = p + glm::vec2(92, s.y - 17);
        const float lk = tecla(r, pt, "F");
        cliques.area(pt - glm::vec2(4, 2), {lk + f_.largura(t) + 12, 15}, 600);
        f_.desenhar(r, t, pt + glm::vec2(lk + 4, 2), cor::bom);
    }
    // Fala atual, aparecendo letra a letra
    if (linha < static_cast<int>(c.falas.size())) {
        const std::u32string tudo = ke::decodificarUtf8(c.falas[linha]);
        // Quebra pelo texto inteiro (as palavras não pulam de linha enquanto aparecem)
        size_t usado = 0;
        float y = p.y + 27;
        const size_t total = std::min<size_t>(static_cast<size_t>(std::max(0, letras)), tudo.size());
        for (const auto& l : linhasCheias) {
            const size_t n = ke::decodificarUtf8(l).size();
            if (usado >= total) break;
            const size_t mostrar = std::min(n, total - usado);
            std::string pedaco;
            size_t k = 0;
            for (char32_t ch : ke::decodificarUtf8(l)) {
                if (k++ >= mostrar) break;
                if (ch < 0x80) pedaco += static_cast<char>(ch);
                else if (ch < 0x800) pedaco += static_cast<char>(0xC0 | (ch >> 6)), pedaco += static_cast<char>(0x80 | (ch & 0x3F));
                else pedaco += static_cast<char>(0xE0 | (ch >> 12)), pedaco += static_cast<char>(0x80 | ((ch >> 6) & 0x3F)),
                     pedaco += static_cast<char>(0x80 | (ch & 0x3F));
            }
            f_.desenhar(r, pedaco, {p.x + 92, y}, cor::texto, true, esc);
            usado += n + 1;  // +1: o espaço que virou quebra de linha
            y += passoLinha;
        }
        // Indicador "continua" piscando quando a fala terminou
        if (static_cast<size_t>(letras) >= tudo.size() && std::fmod(tempo, 0.8f) < 0.5f) {
            const bool ultima = linha + 1 >= static_cast<int>(c.falas.size());
            const std::string t = ultima ? "Fechar" : "Continuar";
            const float xt = p.x + s.x - 26 - f_.largura(t);
            f_.desenhar(r, t, {xt, p.y + s.y - 15}, cor::texto);
            tecla(r, {p.x + s.x - 22, p.y + s.y - 17}, "E");
        }
    }
}

void Hud::menuPausa(ke::Renderer2D& r, const std::vector<std::string>& opcoes, int sel) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.55f});
    const float alt = 40.0f + opcoes.size() * 16.0f;
    const glm::vec2 p{240, 180 - alt / 2};
    desenharPainel(r, p, {160, alt});
    f_.desenharCentralizado(r, "Pausa", {320, p.y + 12}, cor::ouro, true, 2);
    for (size_t i = 0; i < opcoes.size(); ++i) {
        const bool s = static_cast<int>(i) == sel;
        const float y = p.y + 32 + i * 16.0f;
        if (s) r.retangulo({p.x + 10, y - 5}, {140, 12}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 10, y - 7}, {140, 16}, static_cast<int>(i));
        f_.desenharCentralizado(r, opcoes[i], {320, y}, s ? cor::ouro : cor::texto);
    }
}

// ---------- Fase 12: o Conselho Real e as decisões ----------

std::string Hud::textoEfeito(const CargoDef& c, float v) const {
    if (c.efeito == "seguranca") return std::format("+{} de segurança", static_cast<int>(std::round(v)));
    if (c.efeito == "impostos") return std::format("+{}% de impostos", static_cast<int>(std::round(v * 100)));
    if (c.efeito == "comida") return std::format("+{}% de comida", static_cast<int>(std::round(v * 100)));
    return std::format("+{} de madeira e pedra por noite", static_cast<int>(std::round(v)));
}

void Hud::painelConselho(ke::Renderer2D& r, const World& w, int sel, const std::string& proposto, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const glm::vec2 p{60, 22}, s{520, 316};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Conselho Real", {320, p.y + 12}, cor::ouro, true, 2);
    const std::string rodape = "W/S cargo   A/D conselheiro   E nomear   G ou Esc fechar";
    if (!w.conselhoFormado()) {
        float y = p.y + 50;
        const std::string t = std::format("Valdren ainda não tem um conselho. Quando o reino tiver {} obras de pé, o povo pedirá um.",
                                          dados_.conselho.obrasParaFormar);
        for (const auto& l : quebrarLinhas(f_, t, static_cast<int>(s.x) - 60)) f_.desenharCentralizado(r, l, {320, y}, cor::texto), y += 12;
        cena(r, "conselho", {200, y + 16}, {240, 135});
        rodapeTeclas(r, "G ou Esc fechar", p.y + s.y - 12);
        return;
    }
    f_.desenharCentralizado(r, "Contente, rende muito. Descontente, faz o mínimo.", {320, p.y + 25}, cor::apagado);
    const float xR = p.x + 16, xO = p.x + 210, xT = p.x + 60;  // 1.31: xT = depois do retrato
    float y = p.y + 42;
    const auto& cargos = dados_.conselho.cargos;
    for (size_t i = 0; i < cargos.size(); ++i) {
        const CargoDef& c = cargos[i];
        const bool marcada = static_cast<int>(i) == sel;
        const std::string atual = w.ocupante(c.id);
        // Na linha selecionada aparece o candidato que o herdeiro está olhando
        const std::string quem = marcada ? proposto : atual;
        const bool mudando = marcada && proposto != atual;
        if (marcada) r.retangulo({p.x + 8, y - 4}, {s.x - 16, 45}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 4}, {s.x - 16, 45}, static_cast<int>(i));
        if (quem.empty() || !retrato(r, "mini/" + quem, {xR, y - 1}, 36)) r.contorno({xR - 1, y - 2}, {38, 38}, cor::borda);
        f_.desenhar(r, c.nome, {xT, y}, cor::ouro);
        const std::string nome = quem.empty() ? "vago" : dados_.npcs.at(quem).nome;
        const std::string seletor = "< " + nome + " >";
        const float brilho = mudando ? 0.85f + 0.15f * std::sin(tempo * 5.0f) : 1.0f;
        f_.desenhar(r, seletor, {xO, y}, mudando ? cor::ouro * glm::vec4(brilho, brilho, brilho, 1) : quem.empty() ? cor::apagado : cor::texto);
        cliques.area({xO - 4, y - 3}, {14, 13}, 300 + static_cast<int>(i));
        cliques.area({xO + f_.largura(seletor) - 10.0f, y - 3}, {14, 13}, 310 + static_cast<int>(i));
        if (mudando) f_.desenhar(r, "E nomeia", {xO + f_.largura(seletor) + 10.0f, y}, cor::ouro);
        y += 12;
        f_.desenhar(r, c.descricao, {xT + 6, y}, cor::apagado);
        if (!quem.empty()) {
            const float apt = c.aptidaoDe(quem);
            const std::string oficio = apt >= 0.8f ? "no ofício certo" : apt <= 0.4f ? "fora do ofício" : "dá conta";
            f_.desenhar(r, oficio, {p.x + s.x - 16 - f_.largura(oficio), y}, apt >= 0.8f ? cor::bom : cor::apagado);
        }
        y += 12;
        if (!quem.empty()) {
            // Lealdade em palavra e barra (sem número: só o efeito tem número)
            const auto it = w.lealdade.find(quem);
            const Relacionamento* rel = nullptr;
            for (auto [e, m, rr] : w.reg.view<const Morador, const Relacionamento>().each())
                if (m.id == quem) rel = &rr;
            const int l = it != w.lealdade.end() ? it->second : lealdadeInicial(rel ? rel->afinidade : 0);
            const glm::vec4 cl = l >= 50 ? cor::bom : l >= regra::LEALDADE_INSATISFEITO ? cor::ouro : cor::ruim;
            f_.desenhar(r, palavraLealdade(l, dados_.npcs.at(quem).feminino), {xT + 6, y}, cl);
            barra(r, {xT + 16.0f + f_.largura("Insatisfeito"), y + 1}, 60, l / 100.0f, cl);
            const std::string ef = textoEfeito(c, efeitoNoCargo(c, quem, l));
            f_.desenhar(r, ef, {p.x + s.x - 16 - f_.largura(ef), y}, fatorLealdade(l) > 0.0f ? cor::bom : cor::ruim);
        } else {
            f_.desenhar(r, "Ninguém no cargo: ele não rende nada.", {xT + 6, y}, cor::apagado);
        }
        y += 22;
    }
    // Leis valendo e o caso pendente
    std::string leis;
    for (const auto& id : w.leis)
        if (const auto it = dados_.conselho.leis.find(id); it != dados_.conselho.leis.end()) leis += (leis.empty() ? "" : ", ") + it->second.nome;
    f_.desenhar(r, "Leis", {xR, y}, cor::ouro);
    for (const auto& l : quebrarLinhas(f_, leis.empty() ? "nenhuma" : leis, static_cast<int>(s.x) - 90))
        f_.desenhar(r, l, {xR + 60, y}, leis.empty() ? cor::apagado : cor::texto), y += 11;
    y += 6;
    const int n = static_cast<int>(cargos.size());
    if (const DecisaoDef* d = w.decisaoAtual()) {
        const bool marcada = sel == n;
        if (marcada) r.retangulo({p.x + 8, y - 4}, {s.x - 16, 14}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 4}, {s.x - 16, 14}, n);
        const float pulso = 0.8f + 0.2f * std::sin(tempo * 4.0f);
        f_.desenhar(r, "Caso esperando: " + d->titulo + " (E)", {xR, y}, cor::ouro * glm::vec4(pulso, pulso, pulso, 1));
    } else {
        const int faltam = std::clamp(dados_.conselho.diasEntreDecisoes - (w.relogio.dia - w.ultimaDecisao), 1, dados_.conselho.diasEntreDecisoes);
        f_.desenhar(r, std::format("Nenhum caso esperando. O conselho se reúne em uns {} dia{}.", faltam, faltam > 1 ? "s" : ""), {xR, y},
                    cor::apagado);
    }
    rodapeTeclas(r, rodape, p.y + s.y - 12);
}

void Hud::painelDecisao(ke::Renderer2D& r, const World& w, const DecisaoDef& d, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0.03f, 0.02f, 0.02f, 0.5f});
    const int largura = 306;  // 1.31: as opções à direita; a cena e o caso à esquerda
    std::vector<std::string> texto;
    for (const auto& par : d.texto)
        for (const auto& l : quebrarLinhas(f_, par, 240)) texto.push_back(l);
    // Cada opção: nome, descrição e as falas de quem a apoia no conselho
    struct Bloco {
        std::vector<std::string> desc, falas;
    };
    std::vector<Bloco> blocos;
    float altOpcoes = 0.0f;
    for (const auto& o : d.opcoes) {
        Bloco b;
        b.desc = quebrarLinhas(f_, o.descricao, largura - 20);
        for (const auto& [cargo, op] : d.conselho) {
            const std::string npc = w.ocupante(cargo);
            if (op.first != o.id || npc.empty()) continue;
            const auto it = w.lealdade.find(npc);
            const bool fala = it == w.lealdade.end() || it->second >= regra::LEALDADE_INSATISFEITO;  // descontente nem opina
            for (const auto& l : quebrarLinhas(f_, dados_.npcs.at(npc).nome + ": " + (fala ? "\"" + op.second + "\"" : "(dá de ombros)"), largura - 30))
                b.falas.push_back(l);
        }
        altOpcoes += 15.0f + b.desc.size() * 10.0f + b.falas.size() * 10.0f + 7.0f;
        blocos.push_back(std::move(b));
    }
    const float alt = std::min(352.0f, 62.0f + std::max(145.0f + texto.size() * 11.0f, altOpcoes));
    const glm::vec2 p{20, std::floor(180 - alt / 2)}, s{600, alt};
    const float xD = p.x + 266;
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const float pulso = 0.85f + 0.15f * std::sin(tempo * 3.0f);
    f_.desenharCentralizado(r, "O conselho pede sua decisão", {320, p.y + 11}, cor::apagado);
    f_.desenharCentralizado(r, d.titulo, {320, p.y + 25}, cor::ouro * glm::vec4(pulso, pulso, pulso, 1), true, 2);
    float y = p.y + 40;
    if (cena(r, "decisao_" + d.id, {p.x + 16, y}, {240, 135})) y += 145;
    for (const auto& l : texto) f_.desenhar(r, l, {p.x + 16, y}, cor::texto), y += 11;
    y = p.y + 44;
    for (size_t i = 0; i < d.opcoes.size(); ++i) {
        const Bloco& b = blocos[i];
        const bool marcada = static_cast<int>(i) == sel;
        const float h = 15.0f + b.desc.size() * 10.0f + b.falas.size() * 10.0f;
        if (marcada) r.retangulo({xD, y - 4}, {s.x - 276, h + 2}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({xD, y - 4}, {s.x - 276, h + 2}, static_cast<int>(i));
        f_.desenhar(r, d.opcoes[i].nome, {xD + 6, y}, marcada ? cor::ouro : cor::texto);
        y += 13;
        for (const auto& l : b.desc) f_.desenhar(r, l, {xD + 14, y}, cor::apagado), y += 10;
        for (const auto& l : b.falas) f_.desenhar(r, l, {xD + 18, y}, cor::bom), y += 10;
        y += 9;
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique decidir   Esc decidir depois (G)", p.y + s.y - 11);
}

// ---------- Fase 14: a Guilda dos Aventureiros ----------

std::vector<std::string> Hud::aventureirosRecrutados(const World& w) const {
    std::vector<std::string> v;
    for (const auto& a : dados_.guilda.aventureiros)
        if (w.aventureiros.contains(a.id)) v.push_back(a.id);
    return v;
}

namespace {

const char* palavraPerigo(int p) { return p <= 2 ? "baixo" : p <= 4 ? "médio" : p <= 6 ? "alto" : "mortal"; }
const char* palavraTipo(const std::string& t) { return t == "combate" ? "combate" : t == "saber" ? "saber" : "exploração"; }

}

void Hud::painelGuilda(ke::Renderer2D& r, const World& w, int aba, int sel, int passo, const std::string& destino,
                       const std::vector<std::string>& grupo, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{60, 18}, s{520, 324};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const DadosGuilda& dg = dados_.guilda;
    f_.desenharCentralizado(r, "Guilda dos Aventureiros", {320, p.y + 12}, cor::ouro, true, 2);
    const auto recrutados = aventureirosRecrutados(w);
    // Abas (100, 101, 102)
    const std::string abas[3] = {"Expedição", std::format("Aventureiros ({})", recrutados.size()),
                                 std::format("Relíquias ({}/{} expostas)", w.reliquiasExpostas(), w.vagasReliquias())};
    float xa = 320.0f;
    for (const auto& a : abas) xa -= (f_.largura(a) + 24) / 2.0f;
    for (int i = 0; i < 3; ++i) {
        const float la = static_cast<float>(f_.largura(abas[i]));
        if (i == aba) r.retangulo({xa - 5, p.y + 26}, {la + 10, 12}, {0.45f, 0.36f, 0.22f, 0.5f});
        cliques.area({xa - 5, p.y + 24}, {la + 10, 15}, 100 + i);
        f_.desenhar(r, abas[i], {xa, p.y + 28}, i == aba ? cor::ouro : cor::apagado);
        xa += la + 24;
    }
    r.retangulo({p.x + 12, p.y + 42}, {s.x - 24, 1}, cor::borda);
    const float xR = p.x + 18;
    float y = p.y + 50;
    auto linhaSel = [&](int i, float h, float corte = 0.0f) {
        if (i == sel) r.retangulo({p.x + 10, y - 3}, {s.x - 20 - corte, h}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 10, y - 3}, {s.x - 20 - corte, h}, i);
    };
    auto paragrafo = [&](const std::string& t, glm::vec4 c, int recuo = 0) {
        for (const auto& l : quebrarLinhas(f_, t, static_cast<int>(s.x) - 40 - recuo)) f_.desenhar(r, l, {xR + recuo, y}, c), y += 11;
    };
    // 1.31: cada destino tem a sua cena (os que também são regiões usam a delas)
    auto cenaDestino = [&](const std::string& id) { return id == "pantano" ? std::string("regiao_pantano") : id == "torre_selo" ? std::string("regiao_torre") : "destino_" + id; };
    std::string rodape;
    if (aba == 0) {
        if (!w.expedicao.destino.empty()) {
            // Expedição em curso
            const DestinoDef* d = dg.destino(w.expedicao.destino);
            const int faltam = std::max(0, w.expedicao.volta - w.relogio.dia);
            f_.desenhar(r, "Em expedição: " + (d ? d->nome : w.expedicao.destino), {xR, y}, cor::ouro);
            y += 14;
            paragrafo(faltam == 0 ? "Volta amanhã cedo, no relatório da manhã." : std::format("Volta em {} dia{}, no relatório da manhã.", faltam, faltam > 1 ? "s" : ""),
                      cor::texto);
            std::string nomes;
            for (const auto& id : w.expedicao.grupo) nomes += (nomes.empty() ? "" : ", ") + dg.aventureiro(id)->nome;
            paragrafo("Grupo: " + nomes, cor::texto);
            if (d) paragrafo(std::string("Antes de partir: ") + chanceEmPalavras(w.margemSemSorte(*d, w.expedicao.grupo)) + ".", cor::apagado);
            cena(r, cenaDestino(w.expedicao.destino), {200, std::max(y + 10, p.y + 130)}, {240, 135});
            rodape = "A/D abas   Esc fechar";
        } else if (passo == 0) {
            for (size_t i = 0; i < dg.destinos.size(); ++i) {
                const DestinoDef& d = dg.destinos[i];
                const bool aberto = w.destinoAberto(d);
                linhaSel(static_cast<int>(i), 25, 254);
                if (static_cast<int>(i) == sel) cena(r, aberto ? cenaDestino(d.id) : "destino_oculto", {p.x + s.x - 256, p.y + 50}, {240, 135});
                f_.desenhar(r, aberto ? d.nome : "? ? ?", {xR, y}, !aberto ? cor::apagado : static_cast<int>(i) == sel ? cor::ouro : cor::texto);
                f_.desenhar(r, caber(f_, aberto ? std::format("{} dias   perigo {}   {}", d.dias, palavraPerigo(d.perigo), palavraTipo(d.tipo))
                                                : std::string("Ninguém conhece o caminho. Talvez um mapa..."), 226),
                            {xR + 10, y + 11}, cor::apagado);
                y += 27;
            }
            y += 4;
            if (sel >= 0 && sel < static_cast<int>(dg.destinos.size()) && w.destinoAberto(dg.destinos[sel])) {
                const DestinoDef& d = dg.destinos[sel];
                paragrafo(d.descricao, cor::texto);
                std::string ganhos;
                for (const auto& [rec, faixa] : d.ganhos) ganhos += (ganhos.empty() ? "" : ", ") + std::format("{} a {} de {}", faixa.first, faixa.second, dados_.nomeRecurso(rec));
                paragrafo("Pode render: " + ganhos + (d.reliquias.empty() ? "." : ", e talvez uma relíquia."), cor::apagado);
            }
            rodape = "A/D abas   W/S destino   E montar o grupo   Esc fechar";
        } else {
            const DestinoDef* d = dg.destino(destino);
            f_.desenhar(r, "Grupo para " + (d ? d->nome : destino) + std::format(" (até {})", dg.grupoMax), {xR, y}, cor::ouro);
            y += 15;
            for (size_t i = 0; i < recrutados.size(); ++i) {
                const std::string& id = recrutados[i];
                const AventureiroDef& a = *dg.aventureiro(id);
                const bool no = std::ranges::find(grupo, id) != grupo.end();
                const bool pronto = w.aventureiroPronto(id);
                linhaSel(static_cast<int>(i), 13);
                f_.desenhar(r, no ? "[x]" : "[ ]", {xR, y}, no ? cor::bom : cor::apagado);
                f_.desenhar(r, a.nome, {xR + 26, y}, !pronto ? cor::apagado : static_cast<int>(i) == sel ? cor::ouro : cor::texto);
                const std::string info = d ? std::format("força {}", poderAventureiro(a, w.nivelAventureiro(id), *d)) : "";
                f_.desenhar(r, info, {xR + 230, y}, cor::texto);
                const std::string sit = w.situacaoAventureiro(id);
                f_.desenhar(r, sit, {p.x + s.x - 18 - f_.largura(sit), y}, pronto ? cor::bom : cor::ruim);
                y += 14;
            }
            y += 6;
            const int n = static_cast<int>(recrutados.size());
            linhaSel(n, 14);
            if (d) {
                const int comida = w.comidaExpedicao(*d, static_cast<int>(grupo.size()));
                const std::string t = grupo.empty() ? "Partir (escolha ao menos um aventureiro)"
                                                    : std::format("Partir: {} de comida, {} dias.  {}", comida, d->dias, chanceEmPalavras(w.margemSemSorte(*d, grupo)));
                f_.desenhar(r, t, {xR, y}, grupo.empty() ? cor::apagado : sel == n ? cor::ouro : cor::texto);
            }
            y += 20;
            paragrafo("Especialidade do destino vale +1. Cada expedição que dá certo deixa o grupo mais forte.", cor::apagado);
            rodape = "W/S escolher   E pôr, tirar ou partir   Esc voltar";
        }
    } else if (aba == 1) {
        if (recrutados.empty()) paragrafo("Ninguém ainda. Os aventureiros chegam de manhã depois que a guilda fica pronta.", cor::apagado), cena(r, "guilda", {200, y + 16}, {240, 135});
        for (size_t i = 0; i < recrutados.size(); ++i) {
            const std::string& id = recrutados[i];
            const AventureiroDef& a = *dg.aventureiro(id);
            linhaSel(static_cast<int>(i), 13);
            f_.desenhar(r, a.nome, {xR, y}, static_cast<int>(i) == sel ? cor::ouro : cor::texto);
            f_.desenhar(r, std::format("força {}   nível {}   {}", a.forca + w.nivelAventureiro(id) - 1, w.nivelAventureiro(id), palavraTipo(a.especialidade)),
                        {xR + 200, y}, cor::texto);
            const std::string sit = w.situacaoAventureiro(id);
            f_.desenhar(r, sit, {p.x + s.x - 18 - f_.largura(sit), y}, w.aventureiroPronto(id) ? cor::bom : cor::ruim);
            y += 15;
        }
        if (sel >= 0 && sel < static_cast<int>(recrutados.size())) {
            y += 12;
            const bool rosto = retrato(r, recrutados[sel], {xR, y}, 68);  // 1.31
            paragrafo(dg.aventureiro(recrutados[sel])->descricao, cor::apagado, rosto ? 80 : 0);
        }
        rodape = "A/D abas   W/S escolher   Esc fechar";
    } else {
        if (w.reliquias.empty()) paragrafo("Nenhuma relíquia ainda. Expedições podem trazê-las das ruínas da antiga Valdren.", cor::apagado), cena(r, "guilda", {200, y + 16}, {240, 135});
        for (size_t i = 0; i < w.reliquias.size(); ++i) {
            const EstadoReliquia& e = w.reliquias[i];
            const ReliquiaDef& d = *dg.reliquia(e.id);
            linhaSel(static_cast<int>(i), 13);
            f_.desenhar(r, d.nome, {xR, y}, static_cast<int>(i) == sel ? cor::ouro : cor::texto);
            const std::string marca = std::string(e.id == w.dinastia.reliquia ? "herança, " : "") + (e.exposta ? "exposta" : "guardada");
            f_.desenhar(r, marca, {p.x + s.x - 18 - f_.largura(marca), y}, e.exposta ? cor::bom : cor::apagado);
            y += 14;
        }
        if (sel >= 0 && sel < static_cast<int>(w.reliquias.size())) {
            const EstadoReliquia& e = w.reliquias[sel];
            const ReliquiaDef& d = *dg.reliquia(e.id);
            y = std::max(y + 6, p.y + 180.0f);
            const float yi = y;
            const int rec = item(r, d.id, {xR, y}) ? 42 : 0;  // 1.31: a peça desenhada
            paragrafo(d.texto, cor::texto, rec);
            y = std::max(y + 3, rec ? yi + 36 : 0.0f);
            paragrafo("Efeito exposta: " + textoEfeitos(d.efeitos), cor::bom);
            if (d.amaldicoada && e.purificada) paragrafo("Purificada por Maelis: a maldição se foi.", cor::bom);
            else if (d.amaldicoada && e.conhecida) paragrafo("Maldição: " + textoEfeitos(d.maldicao), cor::ruim);
            // Botões (500 expor/recolher, 501 purificar)
            y += 4;
            const std::string b1 = e.exposta ? "[E] Recolher" : "[E] Expor";
            f_.desenhar(r, b1, {xR, y}, cor::ouro);
            cliques.area({xR - 4, y - 3}, {f_.largura(b1) + 8.0f, 13}, 500);
            if (d.amaldicoada && e.conhecida && !e.purificada) {
                const std::string b2 = "[P] Purificar com Maelis (3 cristais)";
                const float x2 = xR + f_.largura(b1) + 30.0f;
                f_.desenhar(r, b2, {x2, y}, cor::ouro);
                cliques.area({x2 - 4, y - 3}, {f_.largura(b2) + 8.0f, 13}, 501);
            }
        }
        rodape = "A/D abas   W/S escolher   E expor ou recolher   Esc fechar";
    }
    (void)tempo;
    rodapeTeclas(r, rodape, p.y + s.y - 11);
}

// ---------- Fase 11: terras do reino e chefes com escolha ----------

// 1.34: o mapa das Terras: os lugares, as esquadras e as caravanas na estrada; à direita, o lugar escolhido e as ordens
void Hud::painelRegioes(ke::Renderer2D& r, const World& w, const std::string& lugar, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const glm::vec2 p{30, 12}, s{580, 332};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Terras do Reino", {320, p.y + 11}, cor::ouro, true, 2);
    const DadosMundo& dm = dados_.mundo;
    const glm::vec2 m{p.x + 14, p.y + 26}, tm{344, 194};
    cena(r, "mapa_terras", m, tm);
    const ke::SpriteRegion& luz = rec_.regiao("luz");
    const auto conhecidos = w.lugaresDoMapa();
    auto conhece = [&](const std::string& id) { return std::ranges::find(conhecidos, id) != conhecidos.end(); };
    auto situacao = [&](const std::string& id) -> std::pair<std::string, glm::vec4> {
        if (id.starts_with("regiao:")) {
            const EstadoRegiao& e = w.estadoRegioes.at(id.substr(7));
            const bool t = w.transformacao(id.substr(7)) != nullptr;
            if (e.corrupcao >= regra::INVASAO) return {"tomada", cor::ruim};
            if (e.corrupcao >= 60.0f) return {t ? "ameaçada" : "dominada", cor::ruim};
            if (e.corrupcao >= 30.0f) return {"disputada", cor::ouro};
            return {t ? "em paz" : "calma", cor::bom};
        }
        if (id.starts_with("aldeia:")) {
            const EstadoAldeia& e = w.mundoVivo.aldeias.at(id.substr(7));
            if (e.sumiu) return {"abandonada", cor::ruim};
            const std::string grata = e.gratidao >= 2 ? ", grata" : "";
            if (e.prosperidade < 30) return {"em perigo" + grata, cor::ruim};
            if (e.prosperidade >= dm.cresceAcima) return {"prosperando" + grata, cor::bom};
            return {"vivendo" + grata, cor::texto};
        }
        return {"", cor::texto};
    };
    auto nome = [&](const std::string& id) {
        if (id == "valdren") return std::string("Valdren");
        const std::string x = id.substr(id.find(':') + 1);
        if (id.starts_with("aldeia:")) return dm.aldeia(x)->nome;
        return id.starts_with("regiao:") ? w.nomeRegiao(x) : w.regioes.at(x).nome;
    };
    // A sombra vermelha da corrupção e a névoa do que o herdeiro ainda não conhece
    for (const LugarMapa& l : dm.lugares) {
        const bool marco = l.id.starts_with("marco:");
        if (!(marco ? w.visitadas.contains(l.id.substr(6)) : conhece(l.id))) {
            for (int k = 0; k < 2; ++k) r.sprite(luz, m + l.pos - glm::vec2(48, 52), {0.03f, 0.03f, 0.05f, 0.9f}, false, 1.5f);
        } else if (l.id.starts_with("regiao:")) {
            const float c = w.estadoRegioes.at(l.id.substr(7)).corrupcao / 100.0f;
            r.sprite(luz, m + l.pos - glm::vec2(48, 52), {0.55f, 0.04f, 0.08f, (0.6f + 0.06f * std::sin(tempo * 2.0f)) * c}, false, 1.5f);
        }
    }
    // Os lugares: o nome numa plaquinha, a esquadra ao lado e um sinal em quem pediu ajuda
    for (const LugarMapa& l : dm.lugares) {
        const glm::vec2 c = m + l.pos;
        const bool marco = l.id.starts_with("marco:");
        const bool aberto = marco ? w.visitadas.contains(l.id.substr(6)) : conhece(l.id);
        const std::string t = aberto ? nome(l.id) : "?";
        const float lt = static_cast<float>(f_.largura(t)) + 8.0f;
        const glm::vec2 o{std::clamp(c.x - lt / 2, m.x + 1, m.x + tm.x - lt - 1), std::min(c.y + (l.id == "valdren" ? 20.0f : 13.0f), m.y + tm.y - 13)};
        const bool s1 = l.id == lugar;
        r.retangulo(o, {lt, 12}, {0.07f, 0.05f, 0.04f, marco || !aberto ? 0.55f : 0.82f});
        if (s1) r.contorno(o - 1.0f, {lt + 2, 14}, cor::ouro * glm::vec4(1, 1, 1, 0.75f + 0.25f * std::sin(tempo * 4.0f)));
        const glm::vec4 cs = marco || !aberto ? cor::apagado : l.id == "valdren" ? cor::ouro : situacao(l.id).second;
        f_.desenhar(r, t, {o.x + 4, o.y + 2}, cs);
        if (marco || !aberto) continue;
        const int k = static_cast<int>(std::ranges::find(conhecidos, l.id) - conhecidos.begin());
        cliques.area({std::min(o.x, c.x - 22), c.y - 24}, {std::max(lt, 44.0f), o.y + 13 - (c.y - 24)}, ID_LUGAR + k);
        const std::string dica = l.id.starts_with("regiao:")   ? (w.transformacao(l.id.substr(7)) ? w.transformacao(l.id.substr(7))->dica : w.regioes.at(l.id.substr(7)).vida.dica)
                                 : l.id.starts_with("aldeia:") ? dm.aldeia(l.id.substr(7))->descricao
                                                               : std::string("O portão, o castelo e a reserva da Guarda Real.");
        areaDica({c.x - 22, c.y - 24}, {44, 36}, dica);
        int n = 0;
        for (const Esquadra& e : w.esquadras)
            if (e.posto == l.id || (l.id == "valdren" && (e.posto == "reserva" || e.posto == "escolta")))
                r.sprite(rec_.regiao("soldado_0"), glm::round(c + glm::vec2((l.id == "valdren" ? -26 : -30) + 9 * n++, l.id == "valdren" ? -2 : -12)));
        if (std::ranges::any_of(w.mundoVivo.pedidos, [&](const PedidoAberto& q) { return q.aldeia.empty() ? l.id == "valdren" : l.id == "aldeia:" + q.aldeia; })) {
            const glm::vec2 b{c.x + 15, c.y - 26 - std::round(1.5f + 1.5f * std::sin(tempo * 5.0f))};
            r.retangulo(b, {9, 12}, cor::ouro);
            r.contorno(b, {9, 12}, cor::carvao);
            r.retangulo(b + glm::vec2(4, 2), {1, 5}, cor::carvao);
            r.retangulo(b + glm::vec2(4, 8), {1, 1}, cor::carvao);
        }
    }
    // As caravanas na estrada: quanto mais perto do dia, mais perto de Valdren. Saem de trás das plaquinhas e não se amontoam
    if (w.mundoVivoAtivo()) {
        std::vector<glm::vec2> postas;
        for (const AldeiaDef& a : dm.aldeias) {
            const auto it = w.mundoVivo.aldeias.find(a.id);
            const auto rota = dm.rotas.find(a.id);
            if (it == w.mundoVivo.aldeias.end() || rota == dm.rotas.end() || it->second.sumiu || it->second.prosperidade < 20.0f) continue;
            const float falta = static_cast<float>(it->second.proximaCaravana - w.relogio.dia) / static_cast<float>(a.caravana.aCada);
            const float total = glm::distance(rota->second.front(), rota->second.back());
            const float inicio = std::min(0.5f, 40.0f / std::max(1.0f, total));
            float onde = inicio + (0.8f - inicio) * std::clamp(1.0f - falta, 0.0f, 1.0f);
            glm::vec2 q = pontoDaRota(rota->second, onde);
            for (int v = 0; v < 6 && std::ranges::any_of(postas, [&](glm::vec2 o) { return glm::distance(o, q) < 26.0f; }); ++v)
                q = pontoDaRota(rota->second, onde -= 0.09f);  // a de trás espera na fila
            postas.push_back(q);
            q += m;
            int n = 0;
            for (const Esquadra& e : w.esquadras)
                if (e.posto == "escolta:" + a.id) r.sprite(rec_.regiao("soldado_0"), glm::round(q + glm::vec2(6 + 8 * n++, -17)));
            r.sprite(rec_.regiao("carroca"), glm::round(q - glm::vec2(10, 11)), glm::vec4(1.0f), true, 0.6f);
            areaDica(q - glm::vec2(12, 14), {24, 18}, std::format("Caravana de {}: {}", a.nome, a.caravana.nome));
        }
    }
    // Embaixo do mapa: as notícias desta manhã
    float y = m.y + tm.y + 9;
    f_.desenhar(r, "Notícias desta manhã", {m.x, y}, cor::ouro);
    y += 13;
    if (w.mundoVivo.noticias.empty())
        f_.desenhar(r, w.mundoVivoAtivo() ? "Nada de novo longe daqui." : "Limpe a estrada leste: só então chegam notícias das aldeias.", {m.x, y}, cor::apagado);
    for (const auto& t : w.mundoVivo.noticias) {
        const auto ls = quebrarLinhas(f_, t, static_cast<int>(tm.x));
        if (y + 11.0f * ls.size() > p.y + s.y - 16) break;
        for (const auto& lt : ls) f_.desenhar(r, lt, {m.x, y}, cor::texto), y += 11;
        y += 2;
    }
    // À direita: o lugar escolhido
    const float x = m.x + tm.x + 12, larg = p.x + s.x - 14 - x;
    y = m.y;
    f_.desenhar(r, nome(lugar), {x, y}, cor::ouro);
    y += 12;
    const std::string id = lugar.substr(lugar.find(':') + 1);
    const float xT = cena(r, "mini/" + (lugar == "valdren" ? std::string("ala_quartel") : lugar.substr(0, lugar.find(':')) + "_" + id), {x + 1, y + 1}, {60, 32}) ? x + 68 : x;
    const float lT = x + larg - xT;
    if (lugar == "valdren") {
        const int defesa = w.defesaDoReino();
        f_.desenhar(r, std::format("defesa {}", defesa), {xT, y + 2}, cor::texto);
        f_.desenhar(r, w.guardaDisponivel() ? std::format("{} de {} esquadras", w.esquadras.size(), dados_.guarda.esquadrasMax) : "sem Quartel Real", {xT, y + 13}, cor::apagado);
    } else {
        auto [sit, cs] = situacao(lugar);
        if (const Membro* g = w.irmaoEm(lugar)) sit += ", com " + g->nome;  // 1.37: quem governa a aldeia
        f_.desenhar(r, caber(f_, sit, static_cast<int>(lT)), {xT, y}, cs);
        float v = 0.0f;
        std::string l3;
        if (lugar.starts_with("regiao:")) {
            const EstadoRegiao& e = w.estadoRegioes.at(id);
            v = e.corrupcao;
            for (const auto& [rec, q] : producaoRegiao(e, w.regioes.at(id).vida, w.transformacao(id))) l3 += (l3.empty() ? "" : ", ") + std::format("+{} {}", q, minusculo(dados_.nomeRecurso(rec)));
            l3 = !l3.empty() ? "rende " + l3 : abandonada(e, w.relogio.dia) ? std::format("sem visita há {} dias", w.relogio.dia - e.ultimaVisita) : "não rende nada ainda";
            areaDica({xT, y + 10}, {lT, 12}, "Corrupção da região");
        } else {
            const EstadoAldeia& e = w.mundoVivo.aldeias.at(id);
            v = e.prosperidade;
            const int faltam = e.proximaCaravana - w.relogio.dia;
            l3 = e.sumiu ? "" : e.prosperidade < 20 ? "sem caravana" : faltam <= 1 ? "caravana: esta noite" : std::format("caravana: {} dias", faltam);
            areaDica({xT, y + 10}, {lT, 12}, std::format("Prosperidade da aldeia (povo: {})", e.povo));
        }
        barra(r, {xT, y + 13}, lT - 24, v / 100.0f, cs == cor::texto ? cor::ouro : cs);
        f_.desenhar(r, std::format("{:.0f}", v), {xT + lT - 19, y + 12}, cor::texto);
        f_.desenhar(r, caber(f_, l3, static_cast<int>(lT)), {xT, y + 24}, cor::apagado);
    }
    y += 42;
    r.retangulo({x, y}, {larg, 1}, cor::borda);
    y += 6;
    // As ordens: atender o pedido de quem mora ali ou mandar uma esquadra, com a conta da luta à vista
    const auto ordens = w.ordensEm(lugar);
    auto paragrafo = [&](const std::string& t, glm::vec4 c) {
        for (const auto& l : quebrarLinhas(f_, t, static_cast<int>(larg))) f_.desenhar(r, l, {x, y}, c), y += 11;
    };
    for (int k = 0; k < static_cast<int>(ordens.size()); ++k) {
        const World::OrdemMapa& o = ordens[k];
        const bool s1 = k == sel;
        const glm::vec4 fundo{0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)};
        if (o.pedido >= 0) {
            const PedidoAberto& pd = w.mundoVivo.pedidos[o.pedido];
            const auto ls = quebrarLinhas(f_, w.textoPedido(pd), static_cast<int>(larg) - 44);
            const float alt = std::max(42.0f, 11.0f * ls.size() + 15.0f);
            if (s1) r.retangulo({x - 4, y - 3}, {larg + 8, alt}, fundo);
            cliques.area({x - 4, y - 3}, {larg + 8, alt}, k);
            retrato(r, "mini/" + (pd.aldeia.empty() ? pd.def : pd.aldeia), {x + 1, y}, 36);
            float yl = y - 1;
            for (const auto& l : ls) f_.desenhar(r, l, {x + 44, yl}, s1 ? cor::ouro : cor::texto), yl += 11;
            marcaSimNao(r, {x + 44, yl + 1}, w.podeAtender(o.pedido).empty());
            custoEmLinha(r, w.custoPedido(pd), w.inventario, {x + 56, yl + 1});
            const int dias = pd.prazo - w.relogio.dia;
            const std::string prazo = dias <= 0 ? "só hoje" : dias == 1 ? "até amanhã" : std::format("{} dias", dias);
            f_.desenhar(r, prazo, {x + larg - f_.largura(prazo), yl + 1}, dias <= 0 ? cor::ruim : cor::apagado);
            y += alt + 2;
            continue;
        }
        const auto it = std::ranges::find(w.esquadras, o.esquadra, &Esquadra::id);
        if (it == w.esquadras.end()) continue;
        const ResultadoLuta luta = w.previsaoNoPosto(*it, o.posto);
        const std::string conta = std::format("força {:.0f} contra {:.0f}", luta.forca, luta.ameaca);
        const bool socorro = o.posto.starts_with("aldeia:") &&
                             std::ranges::any_of(w.mundoVivo.pedidos, [&](const PedidoAberto& q) { return q.aldeia == id && w.pedidoDeSocorro(q); });
        std::string faz, conta2;
        glm::vec4 c2 = cor::apagado;
        if (o.posto == "reserva") faz = "reserva no portão", conta2 = std::format("+{:.0f} soldados contra a horda", std::round(luta.forca / 6.0f));
        else if (o.posto == "escolta") faz = "todas as caravanas", conta2 = std::format("{:.0f}% do risco; ajuda expedições", dados_.guarda.escoltaCaravana * 100.0f);
        else if (o.posto.starts_with("escolta:")) faz = "escoltar a caravana", conta2 = conta + std::format(", pedágio ×{}", dados_.guarda.escoltaPedagio), c2 = luta.vitoria ? cor::bom : cor::ruim;
        else if (o.posto.starts_with("regiao:")) faz = "guardar a terra", conta2 = conta, c2 = luta.vitoria ? cor::bom : cor::ruim;
        else if (socorro) faz = "socorrer a aldeia", conta2 = conta + ", sem ouro", c2 = luta.vitoria ? cor::bom : cor::ruim;
        else faz = "proteger a aldeia", conta2 = std::format("+{:.1f} de prosperidade por noite", dados_.guarda.protecaoProsperidade);
        if (const size_t pt = conta2.find("+1.5"); pt != std::string::npos) conta2[pt + 2] = ',';
        if (s1) r.retangulo({x - 4, y - 3}, {larg + 8, 25}, fundo);
        if (o.aqui) r.retangulo({x - 4, y - 3}, {2, 25}, cor::bom);
        cliques.area({x - 4, y - 3}, {larg + 8, 25}, k);
        f_.desenhar(r, caber(f_, it->nome + ": " + faz, static_cast<int>(larg)), {x, y - 1}, s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, caber(f_, o.aqui && o.posto != "reserva" ? "já está aqui (E chama de volta)" : o.aqui ? "já está aqui" : conta2, static_cast<int>(larg)), {x, y + 10},
                    o.aqui ? cor::bom : c2);
        y += 27;
    }
    if (w.esquadras.empty())
        paragrafo(w.guardaDisponivel() ? "Forme uma esquadra da Guarda Real (U) para dar ordens pelo mapa." : "Com o Quartel Real no castelo, a Guarda recebe ordens por aqui.", cor::apagado);
    else if (lugar.starts_with("aldeia:") && w.mundoVivo.aldeias.at(id).sumiu) paragrafo("Não há mais ninguém para proteger aqui.", cor::apagado);
    rodapeTeclas(r, ordens.empty() ? "A/D ou clique lugar   R ou Esc fechar" : "A/D ou clique lugar   W/S escolher   E ou clique dar a ordem   R ou Esc fechar", p.y + s.y - 10);
}

void Hud::painelEscolha(ke::Renderer2D& r, const World& w, const EscolhaDef& d, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0.08f, 0.02f, 0.02f, 0.55f});
    const int largura = 306;  // 1.31: como na decisão do conselho
    std::vector<std::string> texto;
    for (const auto& par : d.texto)
        for (const auto& l : quebrarLinhas(f_, w.concorda(par), 240)) texto.push_back(l);
    std::vector<std::vector<std::string>> descricoes;
    float altOpcoes = 0.0f;
    for (const auto& o : d.opcoes) {
        descricoes.push_back(quebrarLinhas(f_, o.descricao, largura - 20));
        altOpcoes += 16.0f + descricoes.back().size() * 10.0f + (w.opcaoDisponivel(o) ? 0.0f : 10.0f) + 6.0f;
    }
    const float alt = std::min(352.0f, 62.0f + std::max(145.0f + texto.size() * 11.0f, altOpcoes + 10.0f));
    const glm::vec2 p{20, std::floor(180 - alt / 2)}, s{600, alt};
    const float xD = p.x + 266;
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const float pulso = 0.85f + 0.15f * std::sin(tempo * 4.0f);
    f_.desenharCentralizado(r, d.titulo, {320, p.y + 14}, cor::ruim * glm::vec4(pulso, pulso, pulso, 1), true, 2);
    float y = p.y + 34;
    if (cena(r, "escolha_" + d.id, {p.x + 16, y}, {240, 135})) y += 145;
    for (const auto& l : texto) f_.desenhar(r, l, {p.x + 16, y}, cor::texto), y += 11;
    y = p.y + 38;
    for (size_t i = 0; i < d.opcoes.size(); ++i) {
        const OpcaoEscolha& o = d.opcoes[i];
        const bool marcada = static_cast<int>(i) == sel;
        const bool pode = w.opcaoDisponivel(o);
        const float h = 16.0f + descricoes[i].size() * 10.0f + (pode ? 0.0f : 10.0f);
        if (marcada) r.retangulo({xD, y - 4}, {s.x - 276, h + 2}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({xD, y - 4}, {s.x - 276, h + 2}, static_cast<int>(i));
        f_.desenhar(r, o.nome, {xD + 6, y}, !pode ? cor::apagado : marcada ? cor::ouro : cor::texto);
        y += 13;
        for (const auto& l : descricoes[i]) f_.desenhar(r, l, {xD + 14, y}, cor::apagado), y += 10;
        if (!pode) f_.desenhar(r, o.requerTexto, {xD + 14, y}, cor::ruim), y += 10;
        y += 9;
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique decidir   Esc pensar mais um pouco", p.y + s.y - 12);
}


// ---------- Fase 15: o fogão ----------

void Hud::painelCozinha(ke::Renderer2D& r, const World& w, int sel, float tempo) {
    const auto& receitas = dados_.cotidiano.receitas;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const float alt = std::max(246.0f, 56.0f + receitas.size() * 26.0f);
    const glm::vec2 p{20, std::floor(180 - alt / 2)}, s{600, alt};
    const float larg = 340.0f;
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, w.concorda("Fogão {do Herdeiro|da Herdeira}"), {320, p.y + 12}, cor::ouro, true, 2);
    const Jogador& j = w.jogador;
    f_.desenharCentralizado(r, std::format("Vida {}/{}   Comida {}", j.vida, j.vidaMax, w.inventario.quantidade("comida")), {320, p.y + 24},
                            cor::apagado);
    for (size_t i = 0; i < receitas.size(); ++i) {
        const ReceitaDef& d = receitas[i];
        const float y = p.y + 40 + i * 26.0f;
        const bool s1 = static_cast<int>(i) == sel;
        const bool pode = w.podeCozinhar(d);
        const int tem = w.inventario.quantidade(d.id);
        if (s1) r.retangulo({p.x + 8, y - 3}, {larg - 8, 25}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 3}, {larg - 8, 25}, static_cast<int>(i));
        f_.desenhar(r, d.nome, {p.x + 14, y}, s1 ? cor::ouro : pode ? cor::texto : cor::apagado);
        f_.desenhar(r, caber(f_, textoPrato(d.efeitos), static_cast<int>(larg) - 146), {p.x + 140, y}, d.efeitos.felicidade != 0.0f ? cor::ouro : cor::bom);
        const std::string t = tem > 0 ? std::format("você tem {}", tem) : "";
        f_.desenhar(r, t, {p.x + larg - 6 - f_.largura(t), y + 11}, cor::texto);
        custoEmLinha(r, d.ingredientes, w.inventario, {p.x + 24, y + 11});
    }
    // Botão de comer o prato selecionado (se houver)
    const ReceitaDef& d = receitas[std::clamp(sel, 0, static_cast<int>(receitas.size()) - 1)];
    const bool temEste = w.inventario.quantidade(d.id) > 0;
    const std::string comer = d.efeitos.felicidade != 0.0f ? "F  servir ao povo" : "F  comer agora";
    const glm::vec2 bc{p.x + 472, p.y + s.y - 22};
    const float lb = static_cast<float>(f_.largura(comer)) + 16;
    r.retangulo(bc - glm::vec2(lb / 2, 6), {lb, 14}, temEste ? glm::vec4(0.25f, 0.4f, 0.22f, 0.8f + 0.1f * std::sin(tempo * 4.0f)) : glm::vec4(0.15f, 0.13f, 0.12f, 0.8f));
    if (temEste) cliques.area(bc - glm::vec2(lb / 2, 6), {lb, 14}, 500);
    f_.desenharCentralizado(r, comer, bc + glm::vec2(0, 1), temEste ? cor::texto : cor::apagado);
    colunaCena(r, "cozinha", {p.x + 356, p.y + 40}, d.descricao);
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique cozinhar   Esc fechar", p.y + s.y + 14);
}

// ---------- Fase 16: o castelo e o brasão ----------

void Hud::painelAlas(ke::Renderer2D& r, const World& w, int sel, float tempo) {
    const auto& alas = dados_.castelo.alas;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.45f});
    const float passo = 38.0f, alt = 62.0f + alas.size() * passo;
    const glm::vec2 p{30, std::floor(172 - alt / 2)}, s{580, alt};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const int vagas = w.vagasAlas(), usadas = static_cast<int>(w.alas.size());
    f_.desenharCentralizado(r, "Alas do Castelo", {320, p.y + 12}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, vagas == 0 ? "Reconstrua a Torre de Menagem para abrir a primeira vaga."
                                          : std::format("{} de {} vagas usadas (cada nível do castelo abre mais uma)", usadas, vagas),
                            {320, p.y + 24}, vagas > usadas ? cor::bom : cor::apagado);
    for (size_t i = 0; i < alas.size(); ++i) {
        const AlaDef& a = alas[i];
        const float y = p.y + 38 + i * passo;
        const bool s1 = static_cast<int>(i) == sel;
        const bool erguida = std::ranges::find(w.alas, a.id) != w.alas.end();
        if (s1) r.retangulo({p.x + 8, y - 3}, {s.x - 16, 37}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 3}, {s.x - 16, 37}, static_cast<int>(i));
        cena(r, "mini/ala_" + a.id, {p.x + 13, y}, {60, 31}, erguida || s1 ? 1.0f : 0.55f);  // 1.31
        f_.desenhar(r, a.nome, {p.x + 84, y + 3}, erguida ? cor::bom : s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, textoAla(a.efeitos), {p.x + 220, y + 3}, cor::bom);
        if (erguida && a.acao) {
            // Fase 20: a ação da ala (custo, recarga) na segunda linha
            const std::string falta = w.podeAgirAla(a.id);
            f_.desenhar(r, "E: " + a.acao->nome, {p.x + 94, y + 16}, falta.empty() ? cor::ouro : cor::apagado);
            custoEmLinha(r, a.acao->custo, w.inventario, {p.x + 104 + f_.largura("E: " + a.acao->nome), y + 16});
            const std::string estado = falta.empty() ? "pronta" : falta;
            f_.desenhar(r, caber(f_, estado, 170), {p.x + s.x - 26 - std::min(170, f_.largura(estado)), y + 16}, falta.empty() ? cor::bom : cor::apagado);
            marcaSimNao(r, {p.x + s.x - 20, y + 16}, falta.empty());
        } else if (erguida) {
            f_.desenhar(r, "erguida", {p.x + s.x - 14 - f_.largura("erguida"), y + 16}, cor::bom);
        } else {
            custoEmLinha(r, a.custo, w.inventario, {p.x + 94, y + 16});
        }
    }
    const AlaDef& d = alas[std::clamp(sel, 0, static_cast<int>(alas.size()) - 1)];
    const float a = 0.8f + 0.2f * std::sin(tempo * 3.0f);
    f_.desenharCentralizado(r, d.descricao, {320, p.y + s.y - 14}, cor::apagado * glm::vec4(a, a, a, 1));
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique erguer   Esc fechar", p.y + s.y + 14);
}

void Hud::editorBrasao(ke::Renderer2D& r, const World& w, const Brasao& b, int sel, float tempo) {
    const DadosCastelo& dc = dados_.castelo;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.55f});
    const glm::vec2 p{50, 26}, s{540, 300};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Brasão da Casa de Valdren", {320, p.y + 12}, cor::ouro, true, 2);
    static const char* rotulos[LINHAS_BRASAO] = {"Forma", "Divisão", "Cor do campo", "Segunda cor", "Símbolo", "Cor do símbolo", "Lema"};
    const std::string valores[LINHAS_BRASAO] = {dc.nomePeca(0, b.forma),   dc.nomePeca(1, b.divisao), dc.nomePeca(2, b.cor1),
                                                dc.nomePeca(3, b.cor2),    dc.nomePeca(4, b.simbolo), dc.nomePeca(5, b.corSimbolo),
                                                std::format("{} de {}", b.lema + 1, dc.lemas.size())};
    const std::string* cores[LINHAS_BRASAO] = {nullptr, nullptr, &b.cor1, &b.cor2, nullptr, &b.corSimbolo, nullptr};
    const float xR = p.x + 18, xV = p.x + 142;
    for (int i = 0; i < LINHAS_BRASAO; ++i) {
        const float y = p.y + 44 + i * 26.0f;
        const bool s1 = i == sel;
        if (s1) r.retangulo({p.x + 10, y - 6}, {286, 22}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 10, y - 6}, {286, 22}, i);
        f_.desenhar(r, rotulos[i], {xR, y}, s1 ? cor::ouro : cor::apagado);
        // < valor >, com as setas clicáveis
        f_.desenhar(r, "<", {xV, y}, cor::ouro);
        cliques.area({xV - 5, y - 5}, {16, 18}, 700 + i);
        float xv = xV + 14;
        if (cores[i]) {
            r.retangulo({xv, y - 1}, {10, 10}, corTintura(dc, *cores[i]));
            r.contorno({xv, y - 1}, {10, 10}, cor::borda);
            xv += 14;
        }
        f_.desenhar(r, valores[i], {xv, y}, cor::texto);
        f_.desenhar(r, ">", {xV + 140, y}, cor::ouro);
        cliques.area({xV + 135, y - 5}, {16, 18}, 720 + i);
    }
    // Prévia grande do escudo, a descrição dos arautos e o lema
    const float esc = 5.0f;
    const glm::vec2 pe{p.x + 410 - TAMANHO_ESCUDO.x * esc / 2, p.y + 34};
    desenharEscudo(r, rec_, dc, b, pe, esc);
    float y = pe.y + TAMANHO_ESCUDO.y * esc + 10;
    for (const auto& l : quebrarLinhas(f_, textoBrasao(dc, b) + ".", 210)) f_.desenharCentralizado(r, l, {p.x + 410, y}, cor::texto), y += 11;
    if (b.lema >= 0 && b.lema < static_cast<int>(dc.lemas.size()))
        for (const auto& l : quebrarLinhas(f_, "\"" + dc.lemas[b.lema] + "\"", 210)) f_.desenharCentralizado(r, l, {p.x + 410, y + 4}, cor::ouro), y += 11;
    // Os estandartes da praça mostram como fica no pano
    desenharPano(r, rec_, dc, b, {p.x + 30, p.y + 236}, 2.0f);
    f_.desenhar(r, "Nos estandartes do reino", {p.x + 66, p.y + 250}, cor::apagado);
    f_.desenhar(r, "e nas bandeiras do castelo", {p.x + 66, p.y + 262}, cor::apagado);
    // Botões
    const glm::vec2 bs{p.x + 170, p.y + s.y - 26};
    const float pulso = 0.85f + 0.15f * std::sin(tempo * 4.0f);
    r.retangulo(bs, {90, 16}, {0.25f, 0.4f, 0.22f, 0.85f * pulso});
    cliques.area(bs, {90, 16}, 800);
    f_.desenharCentralizado(r, "Salvar (E)", bs + glm::vec2(45, 8), cor::texto);
    const glm::vec2 bc{p.x + 280, p.y + s.y - 26};
    r.retangulo(bc, {90, 16}, {0.3f, 0.15f, 0.12f, 0.85f});
    cliques.area(bc, {90, 16}, Cliques::FECHAR);
    f_.desenharCentralizado(r, "Cancelar (Esc)", bc + glm::vec2(45, 8), cor::texto);
    rodapeTeclas(r, w.brasaoCriado ? "W/S linha   A/D trocar" : "W/S linha   A/D trocar   (o brasão ainda é o dos reis antigos)", p.y + s.y + 14);
}

// ---------- Fase 17: o histórico das mensagens ----------

void Hud::painelMensagens(ke::Renderer2D& r, int rolagem) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{80, 28}, s{480, 300};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Mensagens", {320, p.y + 12}, cor::ouro, true, 2);
    float y = p.y + 32;
    const float fim = p.y + s.y - 24;
    if (historico_.empty()) f_.desenharCentralizado(r, "Nenhuma mensagem ainda.", {320, y + 20}, cor::apagado);
    for (int i = std::max(0, rolagem); i < static_cast<int>(historico_.size()); ++i) {
        const Mensagem& m = historico_[i];
        const auto linhas = quebrarLinhas(f_, m.texto, static_cast<int>(s.x) - 160);
        if (y + 11.0f * linhas.size() > fim) break;
        f_.desenhar(r, m.quando, {p.x + 14, y}, cor::apagado);
        for (const auto& l : linhas) f_.desenhar(r, l, {p.x + 140, y}, m.cor), y += 11;
        y += 3;
    }
    const std::string rodape = std::format("W/S ou roda rolar   N ou Esc fechar   ({} mensagens)", historico_.size());
    rodapeTeclas(r, rodape, p.y + s.y - 12);
}

// ---------- Fase 18: o povo com nome ----------

namespace {

std::string oficioDe(const DadosPovo& d, const Habitante& h) {
    const ProfissaoDef* p = d.profissao(h.profissao);
    const TracoDef* t = d.traco(h.traco);
    const bool ela = d.mulher(h.nome);
    return std::format("{}, {}", p ? p->nomeDe(ela) : "sem ofício", t ? t->nomeDe(ela) : "comum");
}

}

void Hud::fichaHabitante(ke::Renderer2D& r, const World& w, int id) {
    const Habitante* h = w.habitante(id);
    if (!h) return;
    const DadosPovo& dp = dados_.povo;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.35f});
    const glm::vec2 p{150, 74}, s{340, 196};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    // Retrato: o aldeão com a roupa dele, ampliado
    const bool rosto = retrato(r, std::format("aldeao_{}", h->variante), p + glm::vec2(12, 12), 68);
    const float x = p.x + (rosto ? 92 : 14);    float y = p.y + 14;
    f_.desenhar(r, h->nomeCompleto(), {x, y - 3}, cor::ouro, true, 2);
    y += 13;
    f_.desenhar(r, oficioDe(dp, *h), {x, y}, cor::apagado);
    y += 12;
    const Relogio chegada{h->chegou};
    f_.desenhar(r, std::format("Mora aqui desde {}, dia {}", nomeEstacao(chegada.estacao()), chegada.diaDaEstacao()), {x, y}, cor::apagado);
    y += 16;
    const auto familia = w.parentes(*h);
    std::string nomes;
    for (size_t i = 0; i < familia.size() && i < 4; ++i) nomes += (i ? ", " : "") + familia[i]->nome;
    if (familia.size() > 4) nomes += std::format(" e mais {}", familia.size() - 4);
    for (const auto& l : quebrarLinhas(f_, familia.empty() ? (dp.mulher(h->nome) ? "Família: chegou sozinha." : "Família: chegou sozinho.") : "Família: " + nomes, static_cast<int>(p.x + s.x - x - 12)))
        f_.desenhar(r, l, {x, y}, cor::texto), y += 11;
    y = std::max(y + 6, p.y + 90);
    const DesejoDef* d = dp.desejo(h->desejo);
    const TracoDef* t = dp.traco(h->traco);
    if (d) {
        f_.desenhar(r, "Deseja " + d->texto + ".", {p.x + 14, y}, cor::texto);
        y += 12;
        const bool impaciente = t && h->esperando > t->paciencia;
        const std::string estado = h->cumprido ? "Desejo realizado." : std::format("Esperando há {} dia{}{}", h->esperando, h->esperando == 1 ? "" : "s",
                                                                                        impaciente ? " (perdendo a paciência)" : "");
        f_.desenhar(r, estado, {p.x + 14, y}, h->cumprido ? cor::bom : impaciente ? cor::ruim : cor::ouro);
        y += 16;
    }
    const std::string fala = h->cumprido || !d ? "\"Valdren é a minha casa agora.\"" : "\"" + d->fala + "\"";
    for (const auto& l : quebrarLinhas(f_, fala, static_cast<int>(s.x) - 28)) f_.desenhar(r, l, {p.x + 14, y}, cor::ouro), y += 11;
    rodapeTeclas(r, "E ou Esc fechar", p.y + s.y - 12);
}

void Hud::painelPovo(ke::Renderer2D& r, const World& w, int sel, int rolagem) {
    const DadosPovo& dp = dados_.povo;
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{50, 22}, s{540, 316};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    int realizados = 0;
    for (const Habitante& h : w.povo) realizados += h.cumprido;
    f_.desenharCentralizado(r, std::format("O povo de Valdren: {} pessoas, {} desejos realizados", w.povo.size() + w.moradoresComNome(), realizados),
                            {320, p.y + 12}, cor::ouro, true, 2);
    f_.desenharCentralizado(r, "Os moradores do conselho e da praça não entram na lista", {320, p.y + 24}, cor::apagado);
    float y = p.y + 42;
    const int n = static_cast<int>(w.povo.size());
    for (int i = std::max(0, rolagem); i < n && i < rolagem + linhasPovo(); ++i) {
        const Habitante& h = w.povo[i];
        const bool s1 = i == sel;
        if (s1) r.retangulo({p.x + 8, y - 3}, {s.x - 16, 13}, {0.45f, 0.36f, 0.22f, 0.45f});
        cliques.area({p.x + 8, y - 3}, {s.x - 16, 13}, i);
        f_.desenhar(r, caber(f_, h.nomeCompleto(), 150), {p.x + 14, y}, s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, caber(f_, oficioDe(dp, h), 140), {p.x + 172, y}, cor::apagado);
        const DesejoDef* d = dp.desejo(h.desejo);
        const std::string desejo = d ? (h.cumprido ? "realizou: " : "deseja ") + d->texto : "";
        f_.desenhar(r, caber(f_, desejo, static_cast<int>(s.x) - 330), {p.x + 320, y}, h.cumprido ? cor::bom : cor::apagado);
        y += 14;
    }
    if (n == 0) f_.desenharCentralizado(r, "Ainda não chegou ninguém além dos sobreviventes.", {320, y + 20}, cor::apagado);
    rodapeTeclas(r, "W/S rolar   E ficha   P ou Esc fechar", p.y + s.y - 12);
}

// ---------- Fase 19: os vizinhos ----------

std::vector<std::string> Hud::acoesVizinhos() const {
    std::vector<std::string> v;
    for (const FaccaoDef& f : dados_.faccoes.faccoes) {
        for (const TratadoDef& t : dados_.faccoes.tratados)
            if (t.faccao == f.id) v.push_back("t:" + t.id);
        for (const MissaoDef& m : dados_.missoes)
            if (m.faccao == f.id) v.push_back("m:" + m.id);
    }
    return v;
}

void Hud::painelVizinhos(ke::Renderer2D& r, const World& w, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{36, 14}, s{568, 332};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    f_.desenharCentralizado(r, "Os Vizinhos de Valdren", {320, p.y + 11}, cor::ouro, true, 2);
    const DadosFaccoes& df = dados_.faccoes;
    // A reputação: três barras de -100 a 100, com o nome de cada ponta (centralizadas)
    static const std::tuple<const char*, const char*, const char*> eixos[] = {
        {"justica", "Tirano", "Justo"}, {"generosidade", "Avarento", "Generoso"}, {"devocao", "Arcano", "Devoto"}};
    constexpr float LB = 44.0f, GAP = 18.0f;
    float total = -GAP;
    for (const auto& [eixo, neg, pos] : eixos) total += f_.largura(neg) + 5 + LB + 5 + f_.largura(pos) + GAP;
    float x = 320 - total / 2;
    for (const auto& [eixo, neg, pos] : eixos) {
        const float v = w.reputacao.eixo(eixo);
        f_.desenhar(r, neg, {x, p.y + 26}, v <= -df.limiteFama ? cor::ruim : cor::apagado);
        const float bx = x + f_.largura(neg) + 5;
        r.retangulo({bx, p.y + 28}, {LB, 4}, {0.12f, 0.1f, 0.09f, 1});
        r.retangulo({bx + LB / 2, p.y + 26}, {1, 8}, cor::borda);
        r.retangulo({std::floor(bx + LB / 2 + v / 100.0f * LB / 2) - 1, p.y + 25}, {3, 10}, cor::ouro);
        f_.desenhar(r, pos, {bx + LB + 5, p.y + 26}, v >= df.limiteFama ? cor::bom : cor::apagado);
        x = bx + LB + 5 + f_.largura(pos) + GAP;
    }
    r.retangulo({p.x + 12, p.y + 40}, {s.x - 24, 1}, cor::borda);
    // Cada povo: relação e, em duas colunas, tratados (esquerda) e missões (direita); W/S segue a ordem de acoesVizinhos
    const auto acoes = acoesVizinhos();
    const float cw = (s.x - 28) / 2;
    float y = p.y + 46;
    int k = 0;
    for (const FaccaoDef& f : df.faccoes) {
        const float rel = w.relacaoCom(f.id);
        const glm::vec4 cr = rel >= 10 ? cor::bom : rel <= -10 ? cor::ruim : cor::texto;
        f_.desenhar(r, f.nome, {p.x + 14, y}, cor::ouro);
        const std::string faixa = std::format("{:+.0f} {}", rel, w.faixaCom(f.id));
        const float fx = p.x + s.x - 14 - f_.largura(faixa);
        f_.desenhar(r, faixa, {fx, y}, cr);
        barra(r, {fx - 78, y + 1}, 70, (rel + 100.0f) / 200.0f, cr);
        y += 13;
        int linhas = 0, nt = 0, nm = 0;
        while (k < static_cast<int>(acoes.size())) {
            const bool tratado = acoes[k].starts_with("t:");
            const std::string id = acoes[k].substr(2);
            std::string nome, detalhe, estado;
            glm::vec4 corEstado = cor::apagado;
            if (tratado) {
                const TratadoDef* t = df.tratado(id);
                if (!t || t->faccao != f.id) break;
                nome = t->nome;
                detalhe = textoTratado(t->efeitos);
                if (w.tratados.contains(id)) estado = "em vigor", corEstado = cor::bom;
                else if (w.relacaoCom(f.id) < t->requer) estado = std::format("pede {:+d}", t->requer);
                else if (!w.inventario.tem(t->custo)) estado = "sem recursos", corEstado = cor::ruim;
                else estado = "E assina", corEstado = cor::ouro;
            } else {
                const auto it = std::ranges::find(dados_.missoes, id, &MissaoDef::id);
                if (it == dados_.missoes.end() || it->faccao != f.id) break;
                nome = it->nome;
                detalhe = it->descricao;
                const auto em = w.missoes.find(id);
                if (em == w.missoes.end()) estado = "E aceita", corEstado = cor::ouro;
                else if (em->second.concluida) estado = "cumprida", corEstado = cor::bom;
                else estado = std::format("{}/{}", std::min(w.progressoMissao(*it), it->objetivo.quantidade), it->objetivo.quantidade);
            }
            const int linha = tratado ? nt++ : nm++;
            linhas = std::max(linhas, linha + 1);
            const glm::vec2 o{p.x + 10 + (tratado ? 0.0f : cw + 8), y + linha * 22.0f};
            const bool s1 = k == sel;
            if (s1) r.retangulo({o.x, o.y - 2}, {cw, 22}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
            cliques.area({o.x, o.y - 2}, {cw, 22}, k);
            f_.desenhar(r, estado, {o.x + cw - 4 - f_.largura(estado), o.y}, corEstado);
            f_.desenhar(r, caber(f_, nome, static_cast<int>(cw) - 16 - f_.largura(estado)), {o.x + 4, o.y}, s1 ? cor::ouro : cor::texto);
            f_.desenhar(r, caber(f_, detalhe, static_cast<int>(cw) - 14), {o.x + 10, o.y + 10}, cor::apagado);
            ++k;
        }
        y += linhas * 22.0f + 6;
    }
    // Detalhes da linha escolhida: descrição, efeitos, custo e o que falta
    r.retangulo({p.x + 12, y}, {s.x - 24, 1}, cor::borda);
    y += 5;
    if (sel >= 0 && sel < static_cast<int>(acoes.size())) {
        const std::string id = acoes[sel].substr(2);
        const float lx = p.x + 60, yd = y;  // 1.31: à esquerda, o rosto de quem lidera
        const int larg = static_cast<int>(s.x) - 76;
        auto descricao = [&](const std::string& t) {
            const auto ls = quebrarLinhas(f_, t, larg);
            for (size_t i = 0; i < std::min<size_t>(2, ls.size()); ++i, y += 11) f_.desenhar(r, ls[i], {lx, y}, cor::texto);
        };
        const FaccaoDef* f = nullptr;
        if (acoes[sel].starts_with("t:")) {
            const TratadoDef* t = df.tratado(id);
            f = df.faccao(t->faccao);
            f_.desenhar(r, f->nome + " - Tratado: " + t->nome, {lx, y}, cor::ouro);
            y += 12;
            descricao(t->descricao);
            f_.desenhar(r, "Todo dia: " + textoTratado(t->efeitos), {lx, y}, cor::bom);
            y += 12;
            const std::string falta = w.podeAssinar(id);
            float cx = lx;
            if (!t->custo.empty()) {
                f_.desenhar(r, "Custa:", {lx, y}, cor::apagado);
                custoEmLinha(r, t->custo, w.inventario, {lx + f_.largura("Custa:") + 6, y});
                cx = lx + 200;
            }
            const std::string estado = w.tratados.contains(id) ? "Em vigor. Romper custa 15 de relação."
                                       : falta.empty()         ? "Pronto para assinar (E)."
                                                               : falta;
            f_.desenhar(r, caber(f_, estado, static_cast<int>(p.x + s.x - 16 - cx)), {cx, y}, falta.empty() ? cor::bom : cor::apagado);
            y += 12;
        } else {
            const auto it = std::ranges::find(dados_.missoes, id, &MissaoDef::id);
            f = df.faccao(it->faccao);
            f_.desenhar(r, f->nome + " - Missão: " + it->nome, {lx, y}, cor::ouro);
            y += 12;
            descricao(it->descricao);
            std::string premio;
            for (const auto& [rid, q] : it->recompensa) premio += std::format("{}{} de {}", premio.empty() ? "" : ", ", q, minusculo(dados_.nomeRecurso(rid)));
            premio += std::format("{}+{} de relação", premio.empty() ? "" : " e ", it->relacao);
            f_.desenhar(r, "Recompensa: " + premio, {lx, y}, cor::bom);
            y += 12;
        }
        retrato(r, "mini/lider_" + f->id, {p.x + 16, yd + 1}, 36);
        f_.desenhar(r, caber(f_, std::format("{}, em {}. {}", f->lider, w.nomeRegiao(f->territorio), f->descricao), larg), {lx, y}, cor::apagado);
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E assina, rompe ou aceita   T ou Esc fechar", p.y + s.y - 10);
}

// ---------- Fase 20: o mercado vivo ----------

void Hud::painelMercado(ke::Renderer2D& r, const World& w, bool corvin, int aba, int sel, int rolagem, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{50, 20}, s{540, 318};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const DadosMercado& dm = dados_.mercado;
    const int nivel = corvin ? 0 : w.nivelMercado();
    f_.desenharCentralizado(r, corvin ? "Banca do Corvin" : "Mercado de Valdren", {320, p.y + 11}, cor::ouro, true, 2);
    f_.desenharCentralizado(r,
                            std::format("Ouro {}   negócios hoje {}/{}   taxa {:.0f}%   {}", w.inventario.quantidade("ouro"), w.mercado.negociadosHoje,
                                        dm.limite(corvin ? 1 : nivel), w.taxaMercado(corvin) * 100, w.estacaoAtual().nome),
                            {320, p.y + 23}, cor::apagado);
    float y = p.y + 34;
    if (corvin) {  // abas: vender e encomendas (ids 900 e 901)
        const char* nomes[] = {"Vender", "Encomendas"};
        for (int a = 0; a < 2; ++a) {
            const glm::vec2 o{320.0f - 110 + a * 112, y};
            r.retangulo(o, {108, 13}, a == aba ? glm::vec4{0.45f, 0.36f, 0.22f, 0.7f} : glm::vec4{0.15f, 0.12f, 0.1f, 0.8f});
            cliques.area(o, {108, 13}, 900 + a);
            f_.desenharCentralizado(r, nomes[a], {o.x + 54, o.y + 3}, a == aba ? cor::ouro : cor::texto);
        }
        y += 18;
    }
    if (corvin && aba == 1) {
        // Encomendas: pagas agora, chegam numa visita do Corvin depois de alguns dias
        for (size_t k = 0; k < dm.encomendas.size(); ++k, y += 26) {
            const EncomendaDef& e = dm.encomendas[k];
            const bool s1 = static_cast<int>(k) == sel;
            if (s1) r.retangulo({p.x + 10, y - 3}, {s.x - 20, 25}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
            cliques.area({p.x + 10, y - 3}, {s.x - 20, 25}, static_cast<int>(k));
            f_.desenhar(r, e.nome, {p.x + 18, y}, s1 ? cor::ouro : cor::texto);
            custoEmLinha(r, e.custo, w.inventario, {p.x + 28, y + 11});
            const auto feita = std::ranges::find(w.mercado.encomendas, e.id, &EncomendaFeita::id);
            const std::string falta = w.podeEncomendar(e.id);
            const std::string estado = feita != w.mercado.encomendas.end() ? std::format("a caminho (dia {} ou depois)", w.entregaEncomenda(*feita))
                                       : falta.empty()                     ? std::format("E encomenda ({} dias)", e.dias)
                                                                           : falta;
            f_.desenhar(r, estado, {p.x + s.x - 18 - f_.largura(estado), y},
                        feita != w.mercado.encomendas.end() ? cor::bom : falta.empty() ? cor::ouro : cor::apagado);
        }
        rodapeTeclas(r, "A/D ou clique trocar a aba   W/S escolher   E encomendar   Esc fechar", p.y + s.y - 10);
        return;
    }
    // Cabeçalho das colunas
    const float xTem = p.x + 170, xCompra = p.x + 222, xVenda = p.x + 316, xTend = p.x + 412;
    f_.desenhar(r, "tem", {xTem, y}, cor::apagado);
    if (!corvin) f_.desenhar(r, "comprar (E)", {xCompra, y}, cor::apagado);
    f_.desenhar(r, corvin ? "vender (E)" : "vender (Q)", {xVenda, y}, cor::apagado);
    f_.desenhar(r, "14 dias", {xTend, y}, cor::apagado);
    y += 12;
    const auto bens = w.bensNoMercado(corvin);
    const int n = static_cast<int>(bens.size());
    if (n == 0) f_.desenharCentralizado(r, corvin ? "Nada que o Corvin queira: traga colheita, peixe ou pratos." : "Nada para negociar.", {320, y + 20}, cor::apagado);
    for (int k = rolagem; k < std::min(n, rolagem + linhasMercado()); ++k, y += 17) {
        const BemDef& b = *bens[k];
        const bool s1 = k == sel;
        if (s1) r.retangulo({p.x + 10, y - 3}, {s.x - 20, 16}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
        cliques.area({p.x + 10, y - 3}, {s.x - 20, 16}, 2000 + k);  // a linha (só seleciona)
        const auto def = dados_.recursos.find(b.id);
        if (def != dados_.recursos.end()) r.sprite(rec_.regiao(def->second.icone), {p.x + 16, y - 1});
        f_.desenhar(r, caber(f_, dados_.nomeRecurso(b.id) + (b.lote > 1 ? std::format(" ({})", b.lote) : ""), 130), {p.x + 30, y},
                    s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, std::to_string(w.inventario.quantidade(b.id)), {xTem, y}, cor::texto);
        // Botões: comprar (id 2k) e vender (id 2k+1), com ✓/✗ além da cor
        auto botao = [&](float x, bool comprar, int preco) {
            const bool pode = w.podeNegociar(b.id, comprar, corvin).empty();
            r.retangulo({x - 2, y - 2}, {86, 12}, pode ? glm::vec4{0.25f, 0.2f, 0.12f, 0.9f} : glm::vec4{0.12f, 0.1f, 0.09f, 0.7f});
            cliques.area({x - 2, y - 2}, {86, 12}, 2 * k + (comprar ? 0 : 1));
            r.sprite(rec_.regiao("icone_ouro"), {x, y - 1});
            f_.desenhar(r, std::to_string(preco), {x + 12, y}, pode ? cor::texto : cor::apagado);
            marcaSimNao(r, {x + 74, y}, pode);
        };
        if (!b.soVenda && !corvin) botao(xCompra, true, w.precoCompraLote(b.id));
        botao(xVenda, false, w.precoVendaLote(b.id, corvin));
        // Tendência: o preço de cada manhã (até 14) e quanto mudou em 7 dias
        const auto it = w.mercado.historico.find(b.id);
        if (it != w.mercado.historico.end() && it->second.size() >= 2) {
            const auto& h = it->second;
            const auto [mn, mx] = std::ranges::minmax(h);
            for (size_t i = 0; i < h.size(); ++i) {
                const float fy = mx > mn ? (h[i] - mn) / (mx - mn) : 0.5f;
                r.retangulo({xTend + i * 4.0f, y + 7 - std::round(fy * 8)}, {3, 2}, cor::ouro);
            }
            const float t = w.tendencia(b.id) * 100;
            const std::string tt = std::abs(t) < 1 ? "=" : std::format("{:+.0f}%", t);
            f_.desenhar(r, tt, {xTend + 60, y}, t >= 1 ? cor::ruim : t <= -1 ? cor::bom : cor::apagado);
        } else {
            f_.desenhar(r, "-", {xTend, y}, cor::apagado);
        }
    }
    if (rolagem > 0) f_.desenharCentralizado(r, "...", {320, p.y + (corvin ? 60.0f : 42.0f)}, cor::apagado);
    if (rolagem + linhasMercado() < n) f_.desenharCentralizado(r, "...", {320, y - 4}, cor::apagado);
    // Detalhe do escolhido: por que o preço está assim e o que impede o negócio
    if (sel >= 0 && sel < n) {
        const BemDef& b = *bens[sel];
        const float ye = p.y + s.y - 46;
        r.retangulo({p.x + 12, ye - 4}, {s.x - 24, 1}, cor::borda);
        const auto pr = w.mercado.pressao.find(b.id);
        const float pressao = pr == w.mercado.pressao.end() ? 0.0f : pr->second;
        f_.desenhar(r,
                    caber(f_, std::format("{}: {:.1f} de ouro a unidade hoje. Estação ×{:.2f}, oferta {:+.0f}%{}.", dados_.nomeRecurso(b.id), w.precoHoje(b.id),
                                          b.fatorEstacao(w.estacaoAtual().id), pressao * 100,
                                          pressao > 0.05f ? " (anda faltando)" : pressao < -0.05f ? " (sobrando)" : ""),
                          static_cast<int>(s.x) - 32),
                    {p.x + 16, ye}, cor::texto);
        const std::string fc = corvin ? w.podeNegociar(b.id, false, true) : w.podeNegociar(b.id, !b.soVenda, false);
        const std::string fv = w.podeNegociar(b.id, false, corvin);
        std::string motivo = corvin ? fv : (fc.empty() || b.soVenda ? fv : fc);
        if (motivo.empty()) motivo = "Comprar sobe o preço, vender baixa; a cada noite o preço volta um pouco ao normal.";
        f_.desenhar(r, caber(f_, motivo, static_cast<int>(s.x) - 32), {p.x + 16, ye + 11}, cor::apagado);
    }
    const std::string rodape = corvin ? "A/D ou clique trocar a aba   W/S escolher   E vender   Esc fechar"
                                      : "W/S escolher   E ou clique compra   Q ou clique vende   Esc fechar";
    rodapeTeclas(r, rodape, p.y + s.y - 10);
}

// ✓ verde ou ✗ vermelho desenhados com pixels (a fonte não tem os símbolos): a cor nunca é a única pista
void Hud::marcaSimNao(ke::Renderer2D& r, glm::vec2 o, bool sim) {
    const glm::vec4 c = sim ? cor::bom : cor::ruim;
    if (sim) {
        for (int i = 0; i < 3; ++i) r.retangulo({o.x + i, o.y + 4 + i}, {1, 1}, c);
        for (int i = 0; i < 5; ++i) r.retangulo({o.x + 3 + i, o.y + 6 - i}, {1, 1}, c);
    } else {
        for (int i = 0; i < 6; ++i) {
            r.retangulo({o.x + i, o.y + 1 + i}, {1, 1}, c);
            r.retangulo({o.x + 5 - i, o.y + 1 + i}, {1, 1}, c);
        }
    }
}

// ---------- Fase 20: o Livro do Reino e as dicas ----------

void Hud::abasLivro(ke::Renderer2D& r, const std::vector<std::string>& nomes, const std::vector<std::string>& teclas, int ativa) {
    const float l = 640.0f / static_cast<float>(std::max<size_t>(1, nomes.size()));
    r.retangulo({0, 345}, {640, 15}, cor::carvao);
    for (size_t k = 0; k < nomes.size(); ++k) {
        const glm::vec2 o{std::floor(k * l), 346};
        const bool s1 = static_cast<int>(k) == ativa;
        r.retangulo(o + glm::vec2(1, s1 ? 0.0f : 1.0f), {l - 2, s1 ? 14.0f : 13.0f}, s1 ? glm::vec4{0.45f, 0.36f, 0.22f, 0.95f} : glm::vec4{0.13f, 0.11f, 0.09f, 0.95f});
        if (s1) r.retangulo(o + glm::vec2(1, 0), {l - 2, 1}, cor::ouro);
        cliques.area(o, {l, 14}, ID_ABA + static_cast<int>(k));
        f_.desenharCentralizado(r, nomes[k], {o.x + l / 2, 353.5f}, s1 ? cor::ouro : cor::texto);
        areaDica(o, {l, 14}, nomes[k] + " (" + teclas[k] + ")   " + teclaLivro_ + ": próxima aba");
    }
}

void Hud::desenharDica(ke::Renderer2D& r, glm::vec2 mouse, bool soPaineis) {
    const Dica* d = nullptr;
    for (size_t i = soPaineis ? dicasDoHud_ : 0; i < dicas_.size(); ++i) {  // a última registrada vence (fica por cima)
        const Dica& x = dicas_[i];
        if (mouse.x >= x.min.x && mouse.y >= x.min.y && mouse.x < x.max.x && mouse.y < x.max.y) d = &x;
    }
    if (!d) return;
    const int esc = escalaTexto_;
    const auto ls = quebrarLinhas(f_, d->texto, esc == 2 ? 150 : 260);
    float largura = 0.0f;
    for (const auto& l : ls) largura = std::max(largura, static_cast<float>(f_.largura(l, esc)));
    const float alt = ls.size() * (esc == 2 ? 18.0f : 11.0f) + 6;
    glm::vec2 o = mouse + glm::vec2(10, 12);
    o.x = std::clamp(o.x, 2.0f, 638.0f - largura - 10);
    if (o.y + alt > 358) o.y = mouse.y - alt - 4;
    r.retangulo(o, {largura + 10, alt}, {0.090f, 0.067f, 0.055f, 0.97f});
    r.contorno(o, {largura + 10, alt}, cor::borda);
    for (size_t i = 0; i < ls.size(); ++i) f_.desenhar(r, ls[i], o + glm::vec2(5, 4 + i * (esc == 2 ? 18.0f : 11.0f)), cor::texto, true, esc);
}

// ---------- Fase 21: a família ----------

std::vector<std::string> Hud::acoesChamado(const World& w) const {
    std::vector<std::string> v;
    for (const OpcaoChamado& o : w.chamadosOferecidos()) v.push_back("o:" + o.id);
    if (w.chamado.id == "unir" && !w.chamado.cumprido)
        for (const FaccaoDef& f : dados_.faccoes.faccoes) v.push_back("e:" + f.id);
    return v;
}

// A cena de cada chamado: a região da brasa, a obra pronta ou a mesa do conselho
void Hud::cenaDoChamado(ke::Renderer2D& r, const std::string& id, const std::string& alvo, glm::vec2 p) {
    if (id == "cacar") cena(r, "regiao_" + alvo, p, {240, 116});
    else if (id == "unir") cena(r, "conselho", p, {240, 116});
    else {
        cena(r, "era_3", p, {240, 116}, 0.55f);
        const auto obra = dados_.construcoes.find(alvo);
        if (obra == dados_.construcoes.end()) return;
        const ke::SpriteRegion& sp = rec_.regiao(std::format("{}_n{}", alvo, obra->second.nivelMax()));
        const glm::vec2 t(sp.tamanho);
        const glm::vec2 tam = glm::floor(t * std::min(1.5f, 110.0f / t.y));
        r.quad(*sp.textura, {std::floor(p.x + 120 - tam.x / 2), p.y + 114 - tam.y}, tam, sp.uv);
    }
}

// 1.36: com a escolha aberta, dois cartões lado a lado; depois dela, o chamado e o que falta
void Hud::painelChamado(ke::Renderer2D& r, const World& w, int sel, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0.02f, 0.03f, 0.06f, 0.55f});
    const DadosChamados& d = dados_.chamados;
    const Membro& h = w.herdeiro();
    if (const auto opcoes = w.chamadosOferecidos(); !opcoes.empty()) {
        const glm::vec2 p{40, 24}, s{560, 304};
        desenharPainel(r, p, s);
        painelClicavel(p, s);
        f_.desenharCentralizado(r, "O chamado do reinado", {320, p.y + 14}, cor::ouro, true, 2);
        f_.desenharCentralizado(r, std::format("{}º reinado: o que {} vai deixar para Valdren?", w.linhagem.reinado, h.nome), {320, p.y + 29}, cor::apagado);
        const float larg = 264.0f, x0 = 320.0f - (opcoes.size() * (larg + 8.0f) - 8.0f) / 2;
        for (size_t i = 0; i < opcoes.size(); ++i) {
            const ChamadoDef& c = *d.chamado(opcoes[i].id);
            const glm::vec2 q{x0 + i * (larg + 8.0f), p.y + 40}, t{larg, s.y - 60};
            const bool s1 = static_cast<int>(i) == sel;
            r.retangulo(q, t, s1 ? glm::vec4{0.30f, 0.21f, 0.13f, 0.9f} : glm::vec4{0.047f, 0.031f, 0.024f, 0.42f});
            const float pulso = 0.8f + 0.2f * std::sin(tempo * 4.0f);
            r.contorno(q, t, s1 ? cor::ouro * glm::vec4(pulso, pulso, pulso, 1) : cor::borda);
            cliques.area(q, t, static_cast<int>(i));
            cenaDoChamado(r, opcoes[i].id, opcoes[i].alvo, q + glm::vec2(12, 11));
            float y = q.y + 134;
            f_.desenhar(r, c.nome, {q.x + 12, y}, s1 ? cor::ouro : cor::texto, true, 2);
            y += 17;
            // Onde (a região) ou o quê (o nome da obra)
            std::string alvo;
            if (c.id == "cacar") alvo = "Onde: " + w.nomeRegiao(opcoes[i].alvo) + ".";
            if (c.id == "obra") {
                const BuildingDef& o = dados_.construcoes.at(opcoes[i].alvo);
                const BuildingData* b = w.obraDoTipo(opcoes[i].alvo);
                alvo = "A obra: " + o.nivel(o.nivelMax())->nome + (b ? ", que ficou pela metade." : ".");
            }
            auto paragrafo = [&](const std::string& txt, glm::vec4 cr) {
                for (const auto& l : quebrarLinhas(f_, txt, static_cast<int>(larg) - 24)) f_.desenhar(r, l, {q.x + 12, y}, cr), y += 11;
                y += 2;
            };
            if (!alvo.empty()) paragrafo(alvo, cor::texto);
            paragrafo(c.descricao, cor::apagado);
            paragrafo(c.premio, cor::bom);
            if (w.vocacaoPara(c.id)) paragrafo("Vocação de " + h.nome + ": " + c.facilita + ".", cor::ouro);
        }
        rodapeTeclas(r, "A/D ou mouse escolher   E ou clique aceitar   Esc decidir depois", p.y + s.y - 10);
        return;
    }
    const auto acoes = acoesChamado(w);
    const glm::vec2 s{560, 250}, p{40, 55};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const ChamadoDef* c = d.chamado(w.chamado.id);
    f_.desenharCentralizado(r, c ? c->nome : "O chamado do reinado", {320, p.y + 14}, cor::ouro, true, 2);
    if (!c) {
        f_.desenharCentralizado(r, "Valdren já ouviu todos os chamados.", {320, p.y + 60}, cor::texto);
        rodapeTeclas(r, "Esc fechar", p.y + s.y - 12);
        return;
    }
    cenaDoChamado(r, c->id, w.chamado.alvo, {p.x + 16, p.y + 34});
    float y = p.y + 160;
    for (const auto& l : quebrarLinhas(f_, c->descricao, 240)) f_.desenhar(r, l, {p.x + 16, y}, cor::apagado), y += 11;
    const float xd = p.x + 274;
    const int ld = static_cast<int>(s.x) - 290;
    y = p.y + 36;
    auto linha = [&](const std::string& txt, glm::vec4 cr) {
        for (const auto& l : quebrarLinhas(f_, w.concorda(txt), ld)) f_.desenhar(r, l, {xd, y}, cr), y += 11;
        y += 4;
    };
    linha(w.objetivoDoChamado(), w.chamado.cumprido ? cor::bom : cor::texto);
    linha(c->premio, cor::bom);
    if (w.vocacaoPara(c->id) && !w.chamado.cumprido) linha("Vocação de " + h.nome + ": " + c->facilita + ".", cor::ouro);
    if (!acoes.empty()) {  // os emissários
        y += 2;
        for (size_t i = 0; i < acoes.size(); ++i) {
            const std::string id = acoes[i].substr(2);
            const bool s1 = static_cast<int>(i) == sel, unido = w.povoUnido(id);
            const bool tratado = std::ranges::any_of(w.tratados, [&](const std::string& t) { const TratadoDef* x = dados_.faccoes.tratado(t); return x && x->faccao == id; });
            if (s1) r.retangulo({xd - 4, y - 3}, {static_cast<float>(ld) + 8, 26}, {0.45f, 0.36f, 0.22f, 0.45f});
            cliques.area({xd - 4, y - 3}, {static_cast<float>(ld) + 8, 26}, static_cast<int>(i));
            f_.desenhar(r, dados_.faccoes.faccao(id)->nome, {xd, y}, unido ? cor::bom : s1 ? cor::ouro : cor::texto);
            const std::string rel = std::format("relação {:+.0f} de {:.0f}   {}", w.relacaoCom(id), d.relacao, tratado ? "tratado assinado" : "sem tratado (V)");
            f_.desenhar(r, unido ? "em paz com Valdren" : rel, {xd + 6, y + 11}, unido ? cor::bom : cor::apagado);
            y += 27;
        }
        const std::string falta = w.podeMandarEmissario(acoes[std::clamp(sel, 0, static_cast<int>(acoes.size()) - 1)].substr(2));
        f_.desenhar(r, "Emissário:", {xd, y + 2}, cor::apagado);
        custoEmLinha(r, w.custoEmissario(), w.inventario, {xd + f_.largura("Emissário:") + 6, y + 2});
        f_.desenhar(r, falta.empty() ? "pronto para partir" : falta, {xd + 130, y + 2}, falta.empty() ? cor::bom : cor::ruim);
    }
    rodapeTeclas(r, acoes.empty() ? "Esc fechar" : "W/S ou mouse escolher   E ou clique mandar o emissário   Esc fechar", p.y + s.y - 12);
}

std::vector<std::string> Hud::acoesFamilia(const World& w) const {
    std::vector<std::string> v;
    const Membro& h = w.herdeiro();
    const Membro* c = w.linhagem.membro(h.conjuge);
    if (w.pretendente()) v.push_back("d:" + std::to_string(w.linhagem.disputa));  // 1.37: a coroa contestada vem primeiro
    if (!c || !c->vivo)
        for (const ConjugeDef& cj : dados_.linhagem.conjuges) v.push_back("c:" + cj.id());
    for (const Membro* f : w.linhagem.filhosDe(h.id))
        if (f->vivo) v.push_back(std::string(f->adulto ? "s:" : "t:") + std::to_string(f->id));
    if (w.dinastiaCompleta()) v.push_back("h:historia");  // 1.38: o livro da família, no canto
    for (const Membro* m : w.irmaosDoReinado()) v.push_back("i:" + std::to_string(m->id));  // 1.37: na árvore, não na lista
    if (w.coroaEterna()) v.push_back("k:chamado");  // 1.36: sempre a última linha
    return v;
}

void Hud::painelFamilia(ke::Renderer2D& r, const World& w, int sel, int confirmar, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{50, 18}, s{540, 324};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const DadosLinhagem& dl = dados_.linhagem;
    const Membro& h = w.herdeiro();
    f_.desenharCentralizado(r, w.dinastia.numero > 1 ? std::format("A {}ª dinastia de Valdren", w.dinastia.numero) : "A Linhagem de Valdren", {320, p.y + 11}, cor::ouro, true, 2);
    // 1.38: quantos chamados faltam para o eco se calar; depois, o livro da família
    if (w.dinastiaCompleta()) {
        const auto ac = acoesFamilia(w);
        const int k = static_cast<int>(std::ranges::find(ac, "h:historia") - ac.begin());
        const glm::vec2 b{p.x + 12, p.y + 7}, bt{f_.largura("O livro da família") + 14.0f, 15};
        r.retangulo(b, bt, k == sel ? glm::vec4{0.45f, 0.36f, 0.22f, 0.45f} : glm::vec4{0.047f, 0.031f, 0.024f, 0.42f});
        r.contorno(b, bt, k == sel ? cor::ouro : cor::borda);
        cliques.area(b, bt, k);
        f_.desenhar(r, "O livro da família", b + glm::vec2(7, 4), k == sel ? cor::ouro : cor::bom);
    } else if (w.coroaEterna()) {
        f_.desenhar(r, std::format("Chamados: {} de {}", w.chamado.feitos.size(), dados_.dinastia.chamados), {p.x + 16, p.y + 11}, cor::apagado);
        areaDica({p.x + 12, p.y + 7}, {110, 15}, std::format("Com {} chamados cumpridos, o eco da Chama se cala e o livro da família se abre.", dados_.dinastia.chamados));
    }
    const int dias = w.diasDeReinado();
    f_.desenharCentralizado(r,
                            std::format("Ano {} do reino   {}º reinado: {} reina há {} dia{}{}", w.anoDoReino(), w.linhagem.reinado, h.nome, dias,
                                        dias == 1 ? "" : "s", dias >= dl.reinadoVelho ? " (envelhecendo)" : ""),
                            {320, p.y + 23}, dias >= dl.reinadoVelho ? cor::ruim : cor::apagado);
    r.retangulo({p.x + 12, p.y + 34}, {s.x - 24, 1}, cor::borda);
    // A árvore: um reinado por linha (quem reinou e com quem casou); os filhos embaixo, ligados por um traço
    float y = p.y + 40;
    {
        // 1.31: à direita, quem reina e, ao lado, quem está na linha escolhida (ou o cônjuge)
        const auto lista = acoesFamilia(w);
        std::string rosto, nome;
        if (sel >= 0 && sel < static_cast<int>(lista.size())) {
            const std::string id = lista[sel].substr(2);
            if (lista[sel].starts_with("c:")) {
                if (const ConjugeDef* cj = dl.conjuge(id)) rosto = cj->npc.empty() ? "conjuge_" + cj->faccao : cj->npc, nome = w.nomeConjuge(*cj);
            } else if (lista[sel].starts_with("k:") || lista[sel].starts_with("h:")) {
                if (const Membro* cj = w.linhagem.membro(h.conjuge)) rosto = retratoDe(w, *cj), nome = cj->nome;
            } else if (const Membro* f = w.linhagem.membro(std::stoi(id))) rosto = retratoDe(w, *f), nome = f->nome;
        } else if (const Membro* cj = w.linhagem.membro(h.conjuge)) rosto = retratoDe(w, *cj), nome = cj->nome;
        const float xr = p.x + s.x - 164;
        if (retrato(r, retratoDe(w, h), {xr, y + 2}, 68)) f_.desenharCentralizado(r, h.nome, {xr + 34, y + 80}, cor::ouro);
        if (!rosto.empty() && retrato(r, rosto, {xr + 80, y + 2}, 68)) f_.desenharCentralizado(r, caber(f_, nome, 78), {xr + 114, y + 80}, cor::texto);
    }
    auto nomeComTracos = [&](const Membro& m) {
        return m.nome + (m.adulto ? " (" + textoTracos(dl, m.tracos, w.mulher(m)) + ")" : std::format(" (criança, {} dias)", w.relogio.dia - m.nasceu));
    };
    // Cabem os dois últimos reinados; os anteriores ficam nas Crônicas
    const int primeiro = std::max(1, w.linhagem.reinado - 1);
    const auto todas = acoesFamilia(w);
    if (primeiro > 1) {
        f_.desenhar(r, std::format("... {} reinado{} antes (nas Crônicas)", primeiro - 1, primeiro > 2 ? "s" : ""), {p.x + 18, y}, cor::apagado);
        y += 12;
    }
    for (int rn = primeiro; rn <= w.linhagem.reinado && y < p.y + 170; ++rn) {
        const auto it = std::ranges::find(w.linhagem.membros, rn, &Membro::reinou);
        if (it == w.linhagem.membros.end()) continue;
        const Membro& rei = *it;
        const Membro* cj = w.linhagem.membro(rei.conjuge);
        const bool atual = rei.id == h.id;
        if (atual) r.retangulo({p.x + 12, y - 2}, {s.x - 188, 12}, {0.45f, 0.36f, 0.22f, 0.35f});
        std::string linha = std::format("{}º  {}", rn, nomeComTracos(rei));
        if (cj) linha += "  +  " + nomeComTracos(*cj);
        if (!rei.vivo) linha += w.mulher(rei) ? "  falecida" : "  falecido";  // a letra da 1.30 não tem a cruz
        f_.desenhar(r, caber(f_, linha, static_cast<int>(s.x) - 200), {p.x + 18, y}, atual ? cor::ouro : cor::texto);
        y += 12;
        const auto filhos = w.linhagem.filhosDe(rei.id);
        if (filhos.empty()) continue;
        // Um filho por linha, ligado ao pai por um traço
        const float topo = y - 3;
        for (const Membro* f : filhos) {
            if (y > p.y + 160) break;
            r.retangulo({p.x + 30, y + 3}, {8, 1}, cor::borda);
            // 1.37: irmão de quem reina: a linha se escolhe e mostra o destino dele
            if (const auto linhaDele = std::ranges::find(todas, "i:" + std::to_string(f->id)); linhaDele != todas.end()) {
                const int k = static_cast<int>(linhaDele - todas.begin());
                const glm::vec2 b{p.x + 40, y - 2}, bt{s.x - 216, 11};
                if (k == sel) r.retangulo(b, bt, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
                cliques.area(b, bt, k);
                const std::string quem = nomeComTracos(*f) + ": ";
                const bool livre = f->destino.empty();
                f_.desenhar(r, quem, {p.x + 42, y}, k == sel ? cor::ouro : cor::texto);
                f_.desenhar(r, caber(f_, livre ? "sem destino (E escolhe)" : w.situacaoDoIrmao(*f), static_cast<int>(s.x) - 220 - f_.largura(quem)), {p.x + 42 + f_.largura(quem), y},
                            livre ? cor::ruim : cor::bom);
                y += 11;
                continue;
            }
            const std::string fl = nomeComTracos(*f) + (f->reinou ? " [reinou]" : "") + (f->vivo ? "" : w.mulher(*f) ? " falecida" : " falecido");
            f_.desenhar(r, caber(f_, fl, static_cast<int>(s.x) - 224), {p.x + 42, y}, f->reinou ? cor::texto : cor::apagado);
            y += 11;
        }
        r.retangulo({p.x + 30, topo}, {1, y - 7 - topo}, cor::borda);
        y += 2;
    }
    // 1.36: o chamado do reinado, sempre a última opção da lista
    if (w.coroaEterna()) {
        const int k = static_cast<int>(acoesFamilia(w).size()) - 1;
        const glm::vec2 b{p.x + s.x - 164, p.y + 134}, bt{148, 32};
        const ChamadoDef* ch = dados_.chamados.chamado(w.chamado.id);
        r.retangulo(b, bt, k == sel ? glm::vec4{0.45f, 0.36f, 0.22f, 0.45f} : glm::vec4{0.047f, 0.031f, 0.024f, 0.42f});
        r.contorno(b, bt, k == sel ? cor::ouro : cor::borda);
        cliques.area(b, bt, k);
        f_.desenhar(r, w.chamado.cumprido ? "Chamado cumprido" : "Chamado do reinado", b + glm::vec2(7, 6), w.chamado.cumprido ? cor::bom : cor::apagado);
        f_.desenhar(r, caber(f_, ch ? ch->nome : w.chamadosOferecidos().empty() ? "Todos já foram cumpridos" : "Escolher (E)", 136), b + glm::vec2(7, 18), k == sel ? cor::ouro : cor::texto);
    }
    // O que os traços de quem reina fazem
    std::string efeitos;
    for (const auto& t : h.tracos)
        if (const TracoLinhagem* x = dl.traco(t)) efeitos += (efeitos.empty() ? "" : "  ") + x->descricao;
    if (const ReliquiaDef* rq = dados_.guilda.reliquia(w.dinastia.reliquia)) efeitos += (efeitos.empty() ? "" : "  ") + std::format("Herança: {} ({}).", rq->nome, textoEfeitos(rq->efeitos));  // 1.38
    f_.desenhar(r, caber(f_, "Quem reina: " + (efeitos.empty() ? std::string("sem traços.") : efeitos), static_cast<int>(s.x) - 36), {p.x + 18, p.y + 172},
                cor::bom);
    r.retangulo({p.x + 12, p.y + 184}, {s.x - 24, 1}, cor::borda);
    // As ações: casar, escolher tutor, passar a coroa
    const auto acoes = acoesFamilia(w);
    y = p.y + 190;
    const auto naLista = std::ranges::count_if(acoes, [](const std::string& a) { return !a.starts_with("k:") && !a.starts_with("i:") && !a.starts_with("h:"); });
    const float passo = naLista > 8 ? 12.5f : 14.0f;  // 1.37: com a coroa contestada são até 9 linhas
    if (naLista == 0)
        f_.desenhar(r, h.conjuge ? std::format("{} com {}. O próximo filho nasce em {} dias.", w.mulher(h) ? "Casada" : "Casado", w.linhagem.membro(h.conjuge)->nome,
                                               std::max(0, w.linhagem.proximoNascimento - w.relogio.dia))
                                 : "Ninguém para casar.",
                    {p.x + 18, y}, cor::apagado), y += 14;
    for (int k = 0; k < static_cast<int>(acoes.size()) && y < p.y + s.y - 20; ++k, y += passo) {
        const std::string& a = acoes[k];
        if (a.starts_with("k:") || a.starts_with("i:") || a.starts_with("h:")) continue;  // o chamado fica embaixo dos retratos; os irmãos, na árvore
        const std::string id = a.substr(2);
        std::string texto, estado;
        bool pode = false;
        if (a.starts_with("c:")) {
            const ConjugeDef* cj = dl.conjuge(id);
            const std::string falta = w.podeCasar(id);
            pode = falta.empty();
            texto = std::format("Casar com {} ({})", w.nomeConjuge(*cj), dl.traco(cj->traco)->nomeDe(cj->npc.empty() ? cj->feminino : dados_.npcs.at(cj->npc).feminino));
            estado = pode ? (cj->dote.empty() ? "E casa" : "E casa (traz dote)") : falta;
        } else if (a.starts_with("d:")) {  // 1.37
            texto = w.pretendente()->nome + " contesta a coroa";
            estado = "E resolve";
            pode = true;
        } else {
            const Membro* f = w.linhagem.membro(std::stoi(id));
            if (a.starts_with("t:")) {
                const CargoDef* cargo = dados_.conselho.cargo(f->tutor);
                const std::string tutor = cargo ? cargo->nome + " (" + dados_.npcs.at(w.ocupante(f->tutor)).nome + ")" : "nenhum";
                texto = std::format("Tutor de {}: {}", f->nome, tutor);
                estado = f->tutor.empty() ? "E escolhe" : std::format("ensina: {}", dl.traco(dl.tutores.at(f->tutor))->nomeDe(w.mulher(*f)));
                pode = true;
            } else {
                const std::string falta = w.podeSuceder(f->id);
                pode = falta.empty();
                texto = std::format("Passar a coroa para {}", f->nome);
                estado = confirmar == f->id ? "E de novo: confirmar!" : pode ? std::format("E passa ({} anos depois)", dl.saltoAnos) : falta;
                if (const Membro* tio = w.quemVaiContestar(); tio && pode && confirmar != f->id) estado = tio->nome + " vai contestar!";  // 1.37
            }
        }
        const bool s1 = k == sel;
        if (s1) r.retangulo({p.x + 12, y - 2}, {s.x - 24, 13}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
        cliques.area({p.x + 12, y - 2}, {s.x - 24, 13}, k);
        marcaSimNao(r, {p.x + 16, y}, pode);
        f_.desenhar(r, caber(f_, texto, 290), {p.x + 28, y}, s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, caber(f_, estado, static_cast<int>(s.x) - 340), {p.x + s.x - 16 - std::min(static_cast<int>(s.x) - 340, f_.largura(estado)), y},
                    confirmar > 0 && a == "s:" + std::to_string(confirmar) ? cor::ruim : pode ? cor::ouro : cor::apagado);
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique fazer   Y ou Esc fechar", p.y + s.y - 10);
}

// ---------- 1.37: o destino dos irmãos ----------

// À esquerda, quem é e o que sente; à direita, os destinos possíveis
void Hud::painelIrmao(ke::Renderer2D& r, const World& w, int id, int sel, float tempo) {
    const Membro* m = w.irmao(id);
    if (!m) return;
    r.retangulo({0, 0}, {640, 360}, {0.02f, 0.03f, 0.06f, 0.55f});
    const glm::vec2 p{40, 22}, s{560, 316};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const bool ela = w.mulher(*m);
    f_.desenharCentralizado(r, "O destino de " + m->nome, {320, p.y + 14}, cor::ouro, true, 2);
    const float x0 = p.x + 18, l0 = 128;
    float y = p.y + 36;
    if (retrato(r, retratoDe(w, *m), {x0 + 16, y}, 96)) y += 106;
    auto texto = [&](const std::string& t, glm::vec4 c) {
        for (const auto& l : quebrarLinhas(f_, t, static_cast<int>(l0))) f_.desenhar(r, l, {x0, y}, c), y += 11;
        y += 3;
    };
    texto(std::format("{} de {}", ela ? "Irmã" : "Irmão", w.herdeiro().nome), cor::apagado);
    texto(textoTracos(dados_.linhagem, m->tracos, ela), cor::texto);
    texto(m->destino.empty() ? "Sem destino." : "Hoje: " + w.situacaoDoIrmao(*m) + ".", m->destino.empty() ? cor::ruim : cor::bom);
    const float limite = dados_.linhagem.irmaos.magoaDisputa;
    f_.desenhar(r, std::format("Mágoa {:.0f}", m->magoa), {x0, y}, m->magoa >= limite ? cor::ruim : cor::texto);
    y += 12;
    barra(r, {x0, y}, l0, m->magoa / 100.0f, m->magoa >= limite ? cor::ruim : cor::ouro);
    r.retangulo({x0 + l0 * limite / 100.0f, y - 2}, {1, 10}, cor::texto);  // a marca de quem contesta
    y += 13;
    texto(m->destino.empty() ? std::format("Cresce a cada noite. Com {:.0f}, contesta a próxima coroação.", limite) : std::string("Com um destino, a mágoa passa."), cor::apagado);
    const auto opcoes = w.destinosDe(id);
    const float x = p.x + 166, larg = s.x - 182;
    y = p.y + 36;
    for (int k = 0; k < static_cast<int>(opcoes.size()); ++k) {
        const auto& o = opcoes[k];
        const bool s1 = k == sel;
        if (s1) r.retangulo({x - 6, y - 3}, {larg + 12, 25}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
        cliques.area({x - 6, y - 3}, {larg + 12, 25}, k);
        marcaSimNao(r, {x - 2, y}, o.atual || o.falta.empty());
        f_.desenhar(r, o.nome, {x + 12, y}, s1 ? cor::ouro : o.atual ? cor::bom : cor::texto);
        if (o.vocacao) f_.desenhar(r, "vocação", {x + 12 + f_.largura(o.nome) + 8, y}, cor::ouro);
        const std::string estado = o.atual ? "está aqui" : o.falta.empty() ? "E envia" : o.falta;
        f_.desenhar(r, estado, {x + larg - f_.largura(estado), y}, o.atual ? cor::bom : o.falta.empty() ? cor::ouro : cor::apagado);
        f_.desenhar(r, caber(f_, o.efeito, static_cast<int>(larg) - 12), {x + 12, y + 11}, cor::apagado);
        y += 26;
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique enviar   Esc voltar", p.y + s.y - 10);
}

// Quem foi esquecido no reinado passado contesta a coroa: três saídas, com a conta à vista
void Hud::painelDisputa(ke::Renderer2D& r, const World& w, int sel, float tempo) {
    const Membro* m = w.pretendente();
    if (!m) return;
    r.retangulo({0, 0}, {640, 360}, {0.02f, 0.03f, 0.06f, 0.55f});
    const glm::vec2 p{60, 52}, s{520, 250};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const bool ela = w.mulher(*m);
    f_.desenharCentralizado(r, "A coroa contestada", {320, p.y + 14}, cor::ouro, true, 2);
    retrato(r, retratoDe(w, *m), {p.x + 20, p.y + 38}, 84);
    const float x = p.x + 122, larg = s.x - 140;
    float y = p.y + 38;
    f_.desenhar(r, m->nome + " (" + textoTracos(dados_.linhagem, m->tracos, ela) + ")", {x, y}, cor::ouro);
    y += 15;
    const std::string fala = concordar("Passou um reinado inteiro sem um destino, {esquecido|esquecida} no castelo. Agora diz que a coroa devia ser sua, e parte do povo escuta.", ela) +
                             std::format(" Cada noite sem resposta custa {:.0f} de felicidade.", dados_.linhagem.irmaos.adiarFelicidade);
    for (const auto& l : quebrarLinhas(f_, fala, static_cast<int>(larg))) f_.desenhar(r, l, {x, y}, cor::texto), y += 11;
    y = p.y + 134;
    const auto opcoes = w.opcoesDaDisputa();
    for (int k = 0; k < static_cast<int>(opcoes.size()); ++k) {
        const auto& o = opcoes[k];
        const bool s1 = k == sel;
        const glm::vec2 b{p.x + 14, y - 4}, bt{s.x - 28, 29};
        if (s1) r.retangulo(b, bt, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
        cliques.area(b, bt, k);
        marcaSimNao(r, {p.x + 20, y}, o.falta.empty());
        f_.desenhar(r, o.nome, {p.x + 34, y}, s1 ? cor::ouro : cor::texto);
        if (!o.falta.empty()) f_.desenhar(r, o.falta, {p.x + s.x - 20 - f_.largura(o.falta), y}, cor::ruim);
        f_.desenhar(r, caber(f_, o.texto, static_cast<int>(s.x) - 54), {p.x + 34, y + 12}, cor::apagado);
        y += 32;
    }
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique decidir   Esc deixar para depois", p.y + s.y - 10);
}

// ---------- 1.15: a Guarda Real ----------

std::vector<std::string> Hud::acoesGuarda(const World& w) const {
    std::vector<std::string> v;
    for (const Esquadra& e : w.esquadras) {
        const std::string id = std::to_string(e.id);
        v.push_back("p:" + id);
        v.push_back("t:" + id);
        v.push_back("r:" + id);
        v.push_back("d:" + id);
    }
    if (static_cast<int>(w.esquadras.size()) < dados_.guarda.esquadrasMax)
        for (const TipoEsquadra& t : dados_.guarda.tipos) v.push_back("f:" + t.id);
    return v;
}

void Hud::painelGuarda(ke::Renderer2D& r, const World& w, int sel, int confirmar, float tempo) {
    r.retangulo({0, 0}, {640, 360}, {0, 0, 0, 0.5f});
    const glm::vec2 p{50, 18}, s{540, 324};
    desenharPainel(r, p, s);
    painelClicavel(p, s);
    const DadosGuarda& dg = dados_.guarda;
    f_.desenharCentralizado(r, "Guarda Real", {320, p.y + 11}, cor::ouro, true, 2);
    std::string soldo;
    for (const auto& [rid, q] : soldoDaNoite(dg, w.esquadras)) soldo += (soldo.empty() ? "" : ", ") + std::format("{} de {}", q, minusculo(dados_.nomeRecurso(rid)));
    f_.desenharCentralizado(r,
                            !w.guardaDisponivel() ? "Erga o Quartel Real no castelo para formar esquadras."
                                                  : std::format("{} de {} esquadras   soldo por noite: {}", w.esquadras.size(), dg.esquadrasMax,
                                                                soldo.empty() ? "nada" : soldo),
                            {320, p.y + 23}, w.guardaDisponivel() ? cor::apagado : cor::ruim);
    r.retangulo({p.x + 12, p.y + 34}, {s.x - 24, 1}, cor::borda);
    const auto acoes = acoesGuarda(w);
    float y = p.y + 40;
    int k = 0;
    float dx = 0.0f;  // 1.31: as linhas da esquadra abrem espaço para o retrato
    auto linha = [&](const std::string& texto, const std::string& estado, bool pode, glm::vec4 corEstado) {
        const bool s1 = k == sel;
        if (s1) r.retangulo({p.x + 12 + dx, y - 2}, {s.x - 24 - dx, 13}, {0.45f, 0.36f, 0.22f, 0.4f + 0.05f * std::sin(tempo * 4.0f)});
        cliques.area({p.x + 12, y - 2}, {s.x - 24, 13}, k);
        marcaSimNao(r, {p.x + 22 + dx, y}, pode);
        f_.desenhar(r, caber(f_, texto, 290), {p.x + 34 + dx, y}, s1 ? cor::ouro : cor::texto);
        f_.desenhar(r, caber(f_, estado, 200), {p.x + s.x - 16 - std::min(200, f_.largura(estado)), y}, corEstado);
        y += 13;
        ++k;
    };
    for (const Esquadra& e : w.esquadras) {
        const TipoEsquadra* t = dg.tipo(e.tipo);
        const Membro* chefe = w.irmaoEm("esquadra:" + std::to_string(e.id));  // 1.37
        f_.desenhar(r, std::format("{} ({}{})", e.nome, t ? t->nome : e.tipo, chefe ? ", com " + chefe->nome : ""), {p.x + 18, y}, cor::ouro);
        const std::string info = std::format("{}/{} soldados   nível {}   força {:.0f}", e.soldados, dg.soldadosMax, e.nivel, w.forcaDaEsquadra(e));
        f_.desenhar(r, info, {p.x + s.x - 16 - f_.largura(info), y}, cor::texto);
        y += 13;
        dx = retrato(r, "mini/" + e.tipo, {p.x + 19, y + 6}, 36) ? 48.0f : 0.0f;
        linha("Posto: " + w.nomePosto(e.posto), "E troca", true, cor::ouro);
        const bool treina = e.nivel < dg.nivelMax && w.inventario.tem(w.custoTreino(e));
        linha("Treinar", e.nivel >= dg.nivelMax ? "nível máximo" : std::format("{} de ouro", w.custoTreino(e).contains("ouro") ? w.custoTreino(e).at("ouro") : 0),
              treina, treina ? cor::ouro : cor::apagado);
        const bool reforca = e.soldados < dg.soldadosMax && w.inventario.tem(w.custoReforco(e));
        linha("Reforçar até " + std::to_string(dg.soldadosMax) + " soldados",
              e.soldados >= dg.soldadosMax ? "completa" : std::format("{} de ouro", w.custoReforco(e).contains("ouro") ? w.custoReforco(e).at("ouro") : 0), reforca,
              reforca ? cor::ouro : cor::apagado);
        linha("Dispensar", confirmar == e.id ? "E de novo: confirmar!" : "E dispensa", true, confirmar == e.id ? cor::ruim : cor::apagado);
        y += 5;
        dx = 0.0f;
    }
    if (k < static_cast<int>(acoes.size())) {
        f_.desenhar(r, "Formar uma esquadra", {p.x + 18, y}, cor::ouro);
        y += 13;
        for (const TipoEsquadra& t : dg.tipos) {
            const std::string falta = w.podeFormar(t.id);
            std::string custo;
            for (const auto& [rid, q] : t.custo) custo += (custo.empty() ? "" : ", ") + std::format("{} {}", q, minusculo(dados_.nomeRecurso(rid)));
            areaDica({p.x + 12, y - 2}, {s.x - 24, 13}, t.nome + ": " + t.descricao);
            linha(std::format("{} ({})", t.nome, custo), falta.empty() ? "E forma" : falta, falta.empty(), falta.empty() ? cor::ouro : cor::apagado);
        }
    }
    if (w.esquadras.empty()) cena(r, "ala_quartel", {200, p.y + 122}, {240, 135});
    // O custo de formar a escolhida e o que cada posto faz
    if (sel >= 0 && sel < static_cast<int>(acoes.size()) && acoes[sel].starts_with("f:"))
        if (const TipoEsquadra* t = dg.tipo(acoes[sel].substr(2))) {
            f_.desenhar(r, "Custa:", {p.x + 18, p.y + s.y - 43}, cor::apagado);
            custoEmLinha(r, t->custo, w.inventario, {p.x + 18 + f_.largura("Custa:") + 6, p.y + s.y - 43});
        }
    f_.desenhar(r, caber(f_, "No mapa das Terras (R) dá para ver cada lugar e mandar a esquadra direto para lá.",
                         static_cast<int>(s.x) - 36),
                {p.x + 18, p.y + s.y - 30}, cor::apagado);
    rodapeTeclas(r, "W/S ou mouse escolher   E ou clique fazer   U ou Esc fechar", p.y + s.y - 10);
}

}
