#pragma once
#include <algorithm>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "Engine/Renderer/Renderer2D.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/UI/BitmapFont.h"
#include "Game/UI/Cliques.h"
#include "Game/World/World.h"

namespace koa {

// Quebra o texto em linhas que caibam em `largura` pixels
std::string caber(const ke::BitmapFont& f, std::string t, int largura);  // corta na largura, com reticências
std::string minusculo(std::string t);                                      // a primeira letra
std::vector<std::string> quebrarLinhas(const ke::BitmapFont& f, const std::string& texto, int largura);

// Interface na tela (coordenadas da tela interna 640×360)
class Hud {
public:
    Hud(ke::ResourceManager& rec, const ke::BitmapFont& f, const GameData& dados) : rec_(rec), f_(f), dados_(dados) {}

    void atualizar(float dt);
    void aviso(std::string texto, glm::vec4 cor);
    void pulsar(const std::string& recurso) { pulso_[recurso] = 0.4f; }
    void acertarRelogio(const Relogio& r);  // fase 17: a hora que vai nas mensagens novas

    void desenhar(ke::Renderer2D& r, const World& w, float tempo);
    void painelConstrucao(ke::Renderer2D& r, const World& w, const std::string& id, const std::vector<std::string>& opcoes, int sel,
                          float tempo);
    void menuPausa(ke::Renderer2D& r, const std::vector<std::string>& opcoes, int selecionada);
    // `letras`: quantos caracteres da fala atual já apareceram
    void caixaDialogo(ke::Renderer2D& r, const Conversa& c, int linha, int letras, float tempo);
    static int tamanhoUtf8(const std::string& s);
    // Fase 5
    void menuObras(ke::Renderer2D& r, const World& w, const std::vector<std::string>& defs, int sel);
    void dicaColocacao(ke::Renderer2D& r, const std::string& nome, bool valido, const std::string& motivo);
    void painelReino(ke::Renderer2D& r, const World& w);
    void relatorioManha(ke::Renderer2D& r, const World& w);
    // Fase 6
    void combate(ke::Renderer2D& r, const World& w, float tempo);  // vida, chefe e missões ativas
    void lojaForja(ke::Renderer2D& r, const World& w, const std::vector<std::string>& itens, int sel);
    void diario(ke::Renderer2D& r, const World& w);
    // Fase 9
    void cronicas(ke::Renderer2D& r, const World& w, int aba, int rolagem, int selFragmento);
    void leitura(ke::Renderer2D& r, const PistaDef& p);
    void lojaMercador(ke::Renderer2D& r, const World& w, const NpcDef& npc, int sel);
    static int paginasVisiveis() { return 5; }  // quantas páginas das Crônicas cabem de uma vez
    // Fase 11
    // 1.34: o mapa das Terras. `lugar` é o escolhido (ids de clique ID_LUGAR + índice em World::lugaresDoMapa);
    // `sel` é a ordem (ids = índice em World::ordensEm)
    static constexpr int ID_LUGAR = 300;
    void painelRegioes(ke::Renderer2D& r, const World& w, const std::string& lugar, int sel, float tempo);
    void painelEscolha(ke::Renderer2D& r, const World& w, const EscolhaDef& d, int sel, float tempo);
    static bool mostraCristal(const World& w);  // a linha de cristal aparece depois das minas
    // Fase 12: `proposto` é quem o herdeiro está olhando para o cargo selecionado (A/D), antes de nomear
    void painelConselho(ke::Renderer2D& r, const World& w, int sel, const std::string& proposto, float tempo);
    void painelDecisao(ke::Renderer2D& r, const World& w, const DecisaoDef& d, int sel, float tempo);
    std::string textoEfeito(const CargoDef& c, float valor) const;  // "+6 segurança", "+22% impostos"...
    // Fase 14: abas 0 expedição, 1 aventureiros, 2 relíquias. Na expedição, passo 0 escolhe o destino e 1 monta o grupo
    void painelGuilda(ke::Renderer2D& r, const World& w, int aba, int sel, int passo, const std::string& destino,
                      const std::vector<std::string>& grupo, float tempo);
    std::vector<std::string> aventureirosRecrutados(const World& w) const;  // na ordem dos dados
    // Fase 15: o fogão (receitas na ordem dos dados; o botão "Comer" usa o id 500)
    void painelCozinha(ke::Renderer2D& r, const World& w, int sel, float tempo);
    // Fase 16: alas do castelo (lista na ordem dos dados) e o editor do brasão (linhas 0..6; setas nos ids 700+linha e 720+linha,
    // "Salvar" no id 800)
    void painelAlas(ke::Renderer2D& r, const World& w, int sel, float tempo);
    void editorBrasao(ke::Renderer2D& r, const World& w, const Brasao& rascunho, int sel, float tempo);
    // Fase 17: o histórico dos avisos (mais novo primeiro), relido com N
    struct Mensagem {
        std::string texto;
        glm::vec4 cor;
        std::string quando;  // "Verão 5, 10:00"
    };
    const std::deque<Mensagem>& historico() const { return historico_; }
    void painelMensagens(ke::Renderer2D& r, int rolagem);
    // Fase 18: a ficha de um habitante e a lista do povo (ids das linhas = índice em World::povo)
    void fichaHabitante(ke::Renderer2D& r, const World& w, int id);
    void painelPovo(ke::Renderer2D& r, const World& w, int sel, int rolagem);
    static int linhasPovo() { return 18; }
    // Fase 19: os vizinhos (reputação, relações, tratados e missões). As linhas que se usam, na ordem:
    // "t:<tratado>" e "m:<missão>" (ids de clique = índice nesta lista)
    std::vector<std::string> acoesVizinhos(const std::string& povo) const;  // 1.39: "p:presente", "t:<tratado>", "m:<missão>"
    void painelVizinhos(ke::Renderer2D& r, const World& w, const std::string& povo, int sel, float tempo);  // um povo de cada vez (cliques ID_LUGAR + índice)
    void baloes(ke::Renderer2D& r, const World& w, glm::vec2 canto, glm::vec2 vista);  // 1.40: o que diz quem passa na terra dos povos (em cima do mundo)
    void painelAudiencia(ke::Renderer2D& r, const World& w, const Audiencia& a, const std::string& resposta, int sel, float tempo);
    // Fase 20: o mercado (linhas = World::bensNoMercado; ids de clique: 2k comprar, 2k+1 vender, 2000+k a linha;
    // no Corvin, abas 900/901 e as encomendas pelo índice)
    void painelMercado(ke::Renderer2D& r, const World& w, bool corvin, int aba, int sel, int rolagem, float tempo);
    static int linhasMercado() { return 12; }
    void marcaSimNao(ke::Renderer2D& r, glm::vec2 pos, bool sim);  // ✓ ou ✗ desenhados (além da cor)
    // Fase 20: o Livro do Reino (faixa de abas embaixo do painel; ids de clique 7100+aba) e o botão no canto (id 7000)
    static constexpr int ID_LIVRO = 7000, ID_OBRAS = 7001, ID_AVISOS = 7002, ID_ABA = 7100;
    static constexpr int COLUNAS_OBRAS = 5;  // 1.30: a grade das obras (a cena anda por ela com WASD)
    // Fase 21: a família. Linhas: "c:<cônjuge>" (casar), "t:<filho>" (tutor), "s:<filho>" (sucessão); ids de clique = índice.
    // confirmar: o filho cuja sucessão espera o segundo E
    // 1.36: o chamado do reinado. Ações: "o:<chamado>" (escolher) ou "e:<facção>" (mandar emissário)
    std::vector<std::string> acoesChamado(const World& w) const;
    void painelChamado(ke::Renderer2D& r, const World& w, int sel, float tempo);
    // 1.38: o livro da família (na última página, sel 0 = seguir reinando, 1 = fundar outra) e a herança.
    // passo 0 = o nome (ids = World::reis), 1 = a relíquia (ids = World::reliquiasParaLevar), 2 = o espaço (ids 0..2)
    static constexpr int ID_PAGINA_ANTES = 7200, ID_PAGINA_DEPOIS = 7201;
    struct Espaco {
        std::string texto;  // "" = vazio
        bool atual = false;  // é o desta partida
    };
    void painelDinastia(ke::Renderer2D& r, const World& w, const std::vector<PaginaHistoria>& livro, int pagina, int sel, float tempo);
    void painelHeranca(ke::Renderer2D& r, const World& w, int passo, int rei, int reliquia, int espaco, const std::vector<Espaco>& espacos, bool confirmar, float tempo);
    // 1.37: o destino de um irmão de quem reina e a coroa contestada
    void painelIrmao(ke::Renderer2D& r, const World& w, int irmao, int sel, float tempo);
    void painelDisputa(ke::Renderer2D& r, const World& w, int sel, float tempo);
    std::vector<std::string> acoesFamilia(const World& w) const;
    void painelFamilia(ke::Renderer2D& r, const World& w, int sel, int confirmar, float tempo);
    // 1.15: a Guarda Real. Linhas: "p:<esq>" posto, "t:" treinar, "r:" reforçar, "d:" dispensar, "f:<tipo>" formar (ids = índice)
    std::vector<std::string> acoesGuarda(const World& w) const;
    void painelGuarda(ke::Renderer2D& r, const World& w, int sel, int confirmar, float tempo);
    // 1.31: ilustração de Assets/UI/cenas/<nome>.png (480×270 px = 240×135 na tela), sem escala: se `tam` for menor, mostra o meio
    bool cena(ke::Renderer2D& r, const std::string& nome, glm::vec2 pos, glm::vec2 tam, float alfa = 1.0f);
    void abasLivro(ke::Renderer2D& r, const std::vector<std::string>& nomes, const std::vector<std::string>& teclas, int ativa);
    // Dicas ao passar o mouse: as áreas entram enquanto a interface é desenhada; a dica vai por cima de tudo no fim
    void areaDica(glm::vec2 pos, glm::vec2 tam, std::string texto) { dicas_.push_back({pos, pos + tam, std::move(texto)}); }
    void desenharDica(ke::Renderer2D& r, glm::vec2 mouse, bool soPaineis = false);  // soPaineis: as do HUD ficam por baixo do painel
    void limparDicas() { dicas_.clear(); }
    void definirEscalaTexto(int e) { escalaTexto_ = std::clamp(e, 1, 2); }
    int escalaTexto() const { return escalaTexto_; }
    void definirPainel(bool aberto);  // 1.30: há painel aberto? (as fitas e as teclas somem de trás dele)
    void desenharAvisos(ke::Renderer2D& r, float y);  // com painel aberto, a cena chama por último
    void definirTeclas(std::string livro, std::string obras, std::string avisos, std::string conselho) {
        teclaLivro_ = std::move(livro), teclaObras_ = std::move(obras), teclaAvisos_ = std::move(avisos), teclaConselho_ = std::move(conselho);
    }

    // Onde cada opção dos painéis apareceu no último quadro (a cena limpa antes de desenhar)
    Cliques cliques;

private:
    void painelClicavel(glm::vec2 p, glm::vec2 s) { cliques.area(p, s, Cliques::PAINEL), painelFim_ = p.y + s.y; }
    void custoEmLinha(ke::Renderer2D& r, const Custo& c, const Inventory& inv, glm::vec2 pos);
    void barra(ke::Renderer2D& r, glm::vec2 pos, float largura, float fracao, glm::vec4 cor);
    // 1.30: as peças da interface nova. tecla e fita devolvem a largura; na fita, `direita` = x é a ponta direita
    float tecla(ke::Renderer2D& r, glm::vec2 pos, const std::string& nome);
    float fita(ke::Renderer2D& r, float x, float y, const std::string& texto, glm::vec4 lado, bool direita = false, const std::string& nomeTecla = "",
               float alfa = 1.0f);
    bool retrato(ke::Renderer2D& r, const std::string& nome, glm::vec2 pos, float lado);  // Assets/UI/retratos/<nome>.png; false = não existe
    bool item(ke::Renderer2D& r, const std::string& id, glm::vec2 pos);  // Assets/UI/itens/<id>.png (relíquias e equipamentos)
    void colunaCena(ke::Renderer2D& r, const std::string& nome, glm::vec2 pos, const std::string& texto);  // cena com um texto embaixo
    std::string retratoDe(const World& w, const Membro& m) const;  // o rosto de alguém da família
    void rodapeTeclas(ke::Renderer2D& r, const std::string& texto, float y);
    void cenaDoChamado(ke::Renderer2D& r, const std::string& id, const std::string& alvo, glm::vec2 p);  // 240×116
    bool telaDoFinal(ke::Renderer2D& r, const World& w, float sombra);  // 1.38: a ilustração do final, em tela cheia
    bool barraEmbaixo(const World& w) const;  // há barra de chefe ou de batalha no pé da tela

public:

private:
    struct Aviso {
        std::string texto;
        glm::vec4 cor;
        float vida;
        bool antigo = false;  // 1.30: já existia quando o painel de agora abriu
    };
    ke::ResourceManager& rec_;
    const ke::BitmapFont& f_;
    const GameData& dados_;
    std::vector<Aviso> avisos_;
    std::map<std::string, float> pulso_;
    std::deque<Mensagem> historico_;
    std::string quandoVisto_;  // o relógio do último quadro, já escrito (para datar as mensagens)
    float tempoDica_ = 12.0f;
    struct Dica {
        glm::vec2 min, max;
        std::string texto;
    };
    std::vector<Dica> dicas_;
    size_t dicasDoHud_ = 0;  // as primeiras são do HUD (recursos, data, botão do Livro)
    int escalaTexto_ = 1;  // fase 20: 2 = texto grande (conversas, avisos e dicas)
    bool painel_ = false;
    float painelFim_ = 0.0f;  // onde acaba o painel deste quadro (0 = nenhum)
    std::string teclaLivro_ = "Tab", teclaObras_ = "B", teclaAvisos_ = "N", teclaConselho_ = "G";
};

}
