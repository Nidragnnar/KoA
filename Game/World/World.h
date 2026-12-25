#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include <entt/entity/registry.hpp>
#include <nlohmann/json_fwd.hpp>

#include "Engine/World/TileMap.h"
#include <random>
#include <set>

#include "Game/Data/GameData.h"
#include "Game/Economy/Economia.h"
#include "Game/Inventory/Inventory.h"
#include "Game/Kingdom/Clock.h"
#include "Game/Kingdom/Kingdom.h"
#include "Game/NPC/Npc.h"
#include "Game/Player/Player.h"
#include "Game/Save/SaveSystem.h"
#include "Game/World/Regioes.h"
#include "Game/World/Terras.h"

namespace koa {

struct Enfeite;  // 1.26: Game/Exploration/Components.h

// Tipos de terreno do tilemap
enum Terreno : uint16_t { T_GRAMA = 0, T_TERRA, T_LAMA, T_AGUA, T_CALCADA, T_MURO, T_QTD };

// Usar: altar e entulho (fase 11); Decidir: chefe rendido
enum class TipoInteracao { Nenhuma, Cortar, Quebrar, Saquear, Construcao, Conversar, Ler, Usar, Decidir, Pescar, Habitante, Receber, Liderar, Vizinhar };

// Uma conversa pronta para a caixa de diálogo
struct Conversa {
    std::string npc, nome, profissao;
    std::vector<std::string> falas;
    int coracoes = 0;
    bool ganhouAmizade = false;
    std::string missao;  // missão oferecida nesta conversa ("" = nenhuma)
    bool loja = false;   // ao fim da conversa abre a banca (mercador)
    std::string presente;  // fase 15: o que o herdeiro pode dar agora com F ("" = nada)
};

// 1.39: o que o emissário na praça diz e o que se pode responder
struct OpcaoAudiencia {
    std::string id, nome, efeito, falta, resposta;  // falta: "" = pode
    Custo custo;
};

struct Audiencia {
    std::string povo, nome, retrato, texto;  // povo "" = não há ninguém
    bool respondida = false;
    std::vector<OpcaoAudiencia> opcoes;
    bool lider = false;  // 1.40: é quem lidera, na terra dele; a conversa continua até a despedida
};

struct AlvoInteracao {
    entt::entity entidade = entt::null;
    TipoInteracao tipo = TipoInteracao::Nenhuma;
    std::string rotulo;  // "Cortar árvore", "Cabana Abandonada"...
    glm::vec2 ponto{0.0f};
};

// O que aconteceu neste passo, para a apresentação (partículas, textos, sons)
struct EventoJogo {
    enum class Tipo {
        Golpe, Esgotou, Ganhou, AbrirConstrucao, Construiu, Aviso, AbrirConversa, Desmaiou, NovoDia, ObraIniciada,
        // Fase 6
        Ataque, AcertouInimigo, InimigoDerrotado, HeroiFerido, HeroiDerrotado, MudouRegiao, MissaoNova, MissaoConcluida, Comeu, Forjou,
        // Fase 7
        EraMudou,
        // Fase 9
        Cronica, Titulo, LerPista,
        // Fase 10
        EventoRaro, Festival,
        // Fase 11
        AbrirEscolha, Transformou,
        // Fase 12
        Decidiu, Nomeou,
        // Fase 13
        HordaChegou, Flecha, PortaoGolpeado, PortaoCaiu, Saque, SoldadoCaiu, BatalhaFim,
        // Fase 14
        Partiu, Reliquia,
        // Fase 15
        Mordida, Presente, AbrirCozinha, Carinho,
        // Fase 16
        AlaErguida, BrasaoNovo,
        // Fase 18
        AbrirFicha,
        // 1.16
        Esquivou, GolpeCarregado, Tiro, FaseChefe, Queimou,
        // 1.19
        Cambaleou, ChefePrepara, GolpeChefe,
        // 1.31: uma ilustração no canto por alguns segundos (alvo = cena, texto = título, recurso = legenda)
        Cartao,
        // 1.39: o emissário na praça
        AbrirAudiencia
    };
    Tipo tipo;
    glm::vec2 pos{0.0f};
    std::string alvo;     // tipo do objeto ou id da construção
    std::string recurso;
    int quantidade = 0;
    std::string texto;
    glm::vec2 ate{0.0f};  // fase 13: para onde a flecha voou
};

struct EntradaMundo {
    glm::vec2 mover{0.0f};
    bool interagir = false;            // toque em E
    bool interagirSegurando = false;   // E segurado: continua golpeando
    bool atacar = false;               // J: golpe de espada
    bool comer = false;                // H: comer para recuperar vida
    bool esquivar = false;             // 1.16: Shift ou botão direito
    bool atacarSegurando = false;      // 1.16: ataque segurado (golpe carregado ao soltar)
};

// Saída de uma região para outra (pisar no retângulo leva ao destino)
struct Saida {
    glm::ivec2 tile{0}, tam{1};
    std::string destino;
    glm::ivec2 chegada{0};
    Direcao dir = Direcao::Baixo;
    std::string requer;  // marco para a passagem estar aberta ("" = sempre)
    int minutos = 0;     // 1.40: quanto a estrada leva (a volta da terra dos povos)
};

struct InfoRegiao {
    std::string id, nome;
    float escuridaoMin = 0.0f;      // a floresta é sempre meio escura; a cripta, quase breu
    glm::vec3 ambiente{1.0f};       // cor da penumbra da região
    bool hostil = false;
    std::vector<Saida> saidas;
    std::vector<std::pair<std::string, glm::ivec2>> spawns;  // inimigos (renascem a cada manhã)
    bool curaComEra = false;        // a floresta clareia conforme o reino prospera
    bool subterranea = false;       // fase 18: o tempo (chuva, neve, neblina) não chega lá
    bool coberta = false;           // 1.29.1: tem teto (a Torre do Selo): nada cruza o céu
    VidaRegiaoDef vida;             // fase 11: corrupção, segurança, prosperidade e transformações
    std::string estilo;             // 1.20: prefixo da arte própria ("pantano" usa pantano_terreno_0_0, pantano_arvore_morta_0...)
    glm::vec3 luzTochas{1.0f, 0.6f, 0.3f};  // 1.20: cor da luz das tochas (violeta na Torre do Selo)
    int era = 0;                    // 1.40: a cara do chão e das plantas fora do vilarejo (0 = cinzas)
    bool neve = false;              // 1.40: no Vale do Lobo cai neve o ano todo
    TerraPovoDef terra;             // 1.40: a terra de um povo vizinho
};

// A partida em si: mapa, objetos (ECS), reino, herói e inventário. Sem janela nem OpenGL.
class World {
public:
    bool carregar(const GameData& dados, const std::filesystem::path& pastaData, std::string* erro = nullptr);
    bool carregarDeTexto(const GameData& dados, const std::string& mapaTxt, const nlohmann::json& def, std::string* erro = nullptr);

    void passo(float dt, const EntradaMundo& in);
    const AlvoInteracao& alvo() const { return alvo_; }
    bool melhorarConstrucao(const std::string& id);
    std::vector<EventoJogo> tirarEventos() { return std::exchange(eventos_, {}); }

    DadosSave capturar() const;
    void aplicar(const DadosSave& d);

    // Moradores
    Conversa conversar(const std::string& npc);   // escolhe a fala, ganha amizade (1×/dia), guarda lembranças
    void encerrarConversa(const std::string& npc);
    entt::entity morador(const std::string& id) const;
    void posicionarMoradores();                   // cada um no lugar da rotina na hora atual
    // Dormir (ou desmaiar às 2:00): novo dia às 6:00 na porta de casa
    void dormir(bool desmaio);
    bool aguardandoDesmaio() const { return desmaioPendente_; }

    // Obras: escolher o lugar e construir (fica pronta na manhã seguinte)
    bool podeConstruir(const std::string& def, glm::ivec2 tile, std::string* motivo = nullptr) const;
    std::string construir(const std::string& def, glm::ivec2 tile);  // id da obra, ou "" se não deu
    int contarConstrucoes(const std::string& def) const;
    // Guia dos primeiros dias: o que fazer agora ("" quando o herdeiro já se virou sozinho)
    std::string proximoPasso() const;
    ResumoReino resumo() const { return calcularResumo(reino, *dados_, estado, modificadorReino(relogio.estacao())); }
    void sincronizarAldeoes();  // tantos aldeões quanto a população pede

    // Regiões (vilarejo, floresta, cripta): só a ativa vive em `mapa`/`reg`
    bool noVilarejo() const { return regiaoAtual == "vilarejo"; }
    // 1.20: prefixo da arte própria do lugar: o da região, ou "coroa" no vilarejo da Coroa Eterna ("" = arte comum)
    std::string estiloVisual() const;
    // 1.23: um enfeite neste ponto ficaria embaixo de uma obra do vilarejo (some enquanto ela estiver lá)
    bool cobertoPorObra(glm::vec2 p) const;
    // 1.26: o enfeite aparece neste ponto agora (era entre a mínima e a de sumir, festival, marco)
    bool enfeiteNaEra(const Enfeite& en, glm::vec2 p) const;
    // 1.24: a casa do morador tem gente acordada (a rotina dele está nela e não é a hora de dormir)
    bool casaAcesa(const std::string& dono) const;
    std::vector<ke::AABB> caixasDasObras() const;  // as caixas das obras do vilarejo (o renderer monta uma vez por quadro)
    static bool dentroDeAlguma(const std::vector<ke::AABB>& caixas, glm::vec2 p) {
        for (const ke::AABB& c : caixas)
            if (p.x >= c.min.x && p.x < c.max.x && p.y >= c.min.y && p.y < c.max.y) return true;
        return false;
    }
    const InfoRegiao& infoAtual() const { return regioes.at(regiaoAtual); }
    bool aCeuAberto() const { return !infoAtual().subterranea && !infoAtual().coberta; }  // o dragão só passa onde há céu
    void entrarRegiao(const std::string& id, glm::ivec2 chegada, Direcao dir);
    float escuridao() const;      // relógio + escuridão mínima da região
    glm::vec3 luzAmbiente() const;

    // Combate e equipamento
    int danoArma() const;
    int defesaArmadura() const;
    int nivelForja() const;       // maior nível de forja pronta (0 = nenhuma)
    bool forjar(const std::string& equip);
    int nivelMercado() const;     // fase 20: o mercado vivo está mais abaixo
    void reviver();               // depois de derrotado: acorda em casa no dia seguinte
    void renascerInimigos();      // de manhã as criaturas voltam (o chefe não, se já caiu)

    // Eras: a transformação se espalha em onda a partir da casa do herdeiro (nunca tudo de uma vez)
    int eraNoTile(glm::ivec2 t) const;
    int eraEm(glm::vec2 px) const { return eraNoTile({static_cast<int>(px.x) / 16, static_cast<int>(px.y - 1) / 16}); }

    // Missões
    std::vector<const MissaoDef*> missoesAtivas() const;
    int progressoMissao(const MissaoDef& m) const;

    // Fase 9: Crônicas, títulos, o mistério, o mercador e os monumentos
    // Registra um acontecimento (uma vez só); se ele tiver página, entra nas Crônicas. true = era novo
    bool marcar(const std::string& marco, const std::string& nome = "", bool silencioso = false);
    const TituloDef& titulo() const;  // o mais alto conquistado
    const std::string& nomeTitulo() const { return titulo().nomeDe(herdeira()); }  // 1.31.1: na forma de quem reina
    std::string concorda(const std::string& texto) const;                           // "{o herdeiro|a herdeira}" na forma de quem reina
    bool mulher(const Membro& m) const;                                             // da família: o morador, a facção ou o nome
    int pistasEncontradas() const;
    int pistasDoAto(int ato) const;  // 1.17
    int totalDoAto(int ato) const;
    bool visitanteHoje(const NpcDef& d) const;  // o mercador está no vilarejo hoje?
    bool comprar(const std::string& npc, const std::string& item);
    bool itemEsgotado(const ItemLoja& i) const { return !i.pista.empty() && marcos.contains("pista:" + i.pista); }
    bool monumentoLiberado(const BuildingDef& d) const { return d.requer.empty() || marcos.contains(d.requer); }
    std::vector<std::string> inscricao(const BuildingData& b) const;  // o que o monumento registra da história real
    std::vector<EntradaCronica> cronicas;

    // Fase 10: estações, acontecimentos raros e o festival (tudo derivado do dia: não vai para o save)
    const EstacaoDef& estacaoAtual() const { return dados_->estacoes.de(relogio.estacao()); }
    const EventoDef* eventoDoDia(int dia) const;  // sorteio fixo por dia ("" nos primeiros dias e no festival)
    const EventoDef* eventoHoje() const { return eventoDoDia(relogio.dia); }
    bool eventoAgora(const std::string& id) const;  // o acontecimento de hoje já começou (à noite)?
    bool festivalNoDia(int dia) const;
    bool festivalHoje() const { return festivalNoDia(relogio.dia); }
    bool festivalAgora() const;
    float forcaInimigos() const;  // dano das criaturas: estação × lua de sangue

    // Fase 11: regiões vivas, regiões que se transformam e chefes com escolha
    std::map<std::string, EstadoRegiao> estadoRegioes;  // só as regiões com "vida"
    const TransformacaoRegiao* transformacao(const std::string& regiao) const;  // a que vale agora (nullptr = original)
    std::string nomeRegiao(const std::string& regiao) const;
    bool regiaoHostil() const;    // a região ativa (a floresta purificada deixa de ser)
    float escuridaoMinAtual() const;
    ModificadorDia modificadorReino(Estacao e, int dia = -1) const;  // estação + regiões + conselho + alas + povo + o tempo do dia (-1 = hoje)
    std::vector<std::string> regioesComVida() const;   // na ordem do mapa
    bool usarCoracao();           // o rito do Coração da Floresta
    bool escorarEntulho();        // abre a passagem das minas
    const EscolhaDef* escolhaDe(entt::entity e) const;
    bool opcaoDisponivel(const OpcaoEscolha& o) const { return o.requer.empty() || marcos.contains(o.requer); }
    bool escolher(const std::string& escolha, const std::string& opcao);
    static constexpr int MADEIRA_ENTULHO = 15;

    // Fase 12: o Conselho Real e as decisões políticas
    std::map<std::string, std::string> conselho;  // cargo → morador (sem entrada = vago)
    std::map<std::string, int> lealdade;          // morador → 0..100 (quem já foi nomeado alguma vez)
    std::set<std::string> leis;                   // leis valendo
    std::string decisaoPendente;                  // caso esperando o herdeiro ("" = nenhum)
    int ultimaDecisao = 0;                        // dia em que o último caso chegou
    bool conselhoFormado() const { return marcos.contains("conselho_formado"); }
    std::string ocupante(const std::string& cargo) const;
    std::string cargoDe(const std::string& npc) const;
    std::vector<std::string> candidatos() const;  // moradores que podem ser nomeados (o mercador não)
    bool nomear(const std::string& cargo, const std::string& npc);  // "" deixa o cargo vago
    float efeitoCargo(const std::string& cargo) const;  // o que o cargo rende hoje (0 = vago ou insatisfeito)
    const DecisaoDef* decisaoAtual() const { return decisaoPendente.empty() ? nullptr : dados_->conselho.decisao(decisaoPendente); }
    bool decisaoPossivel(const DecisaoDef& d) const;
    bool decidir(const std::string& opcao);
    void trazerDecisao(const std::string& id);    // o conselho traz este caso agora (testes e roteiro)

    // Fase 13: hordas e a defesa do portão leste
    int hordaDia = 0;        // dia do ataque avisado (0 = nenhum)
    int hordaNumero = 0;     // hordas que já vieram
    int proximaHorda = 0;    // a próxima não é avisada antes deste dia
    int portaoVida = 0;      // vida do portão da Muralha Leste
    std::vector<std::string> notasDefesa;  // o que a batalha deixou para o relatório da manhã
    const BuildingData* muralha() const;
    int portaoVidaMax() const;
    bool portaoDePe() const { return portaoVidaMax() > 0 && portaoVida > 0; }
    ke::AABB caixaPortao() const;           // o vão do portão na muralha (só segura criaturas)
    int forcaProximaHorda() const;
    int defesaDoReino() const;              // a conta da batalha sem o herdeiro
    void agendarHorda(int dia);             // os batedores avisam (testes e roteiro)
    void iniciarBatalha();
    bool emBatalha() const { return batalha_; }
    int criaturasDaHorda() const;
    int soldadosNoPortao() const;
    Custo custoReparo() const;
    bool repararPortao();

    // Fase 14: a Guilda dos Aventureiros, expedições e relíquias
    std::map<std::string, EstadoAventureiro> aventureiros;  // recrutados pela guilda
    Expedicao expedicao;                                    // destino vazio = nenhuma em curso
    std::vector<EstadoReliquia> reliquias;                  // na ordem em que chegaram
    int nivelGuilda() const;                                // 0 = sem guilda pronta
    int vagasReliquias() const;
    int reliquiasExpostas() const;
    bool aventureiroPronto(const std::string& id) const;
    std::string situacaoAventureiro(const std::string& id) const;  // "pronto", "ferido por 2 dias"...
    int nivelAventureiro(const std::string& id) const;
    bool destinoAberto(const DestinoDef& d) const;
    int comidaExpedicao(const DestinoDef& d, int tamanho) const;
    int margemSemSorte(const DestinoDef& d, const std::vector<std::string>& grupo) const;
    bool partir(const std::string& destino, const std::vector<std::string>& grupo);
    void ganharReliquia(const std::string& id);
    bool exporReliquia(const std::string& id, bool expor);
    bool purificarReliquia(const std::string& id);
    EfeitosReliquia efeitosReliquias() const;  // somados das expostas (com as maldições que valem)
    const EstadoReliquia* estadoReliquia(const std::string& id) const;

    // Fase 15: vida cotidiana
    std::vector<EstadoCanteiro> canteiros;        // um por canteiro da horta (na ordem dos dados)
    int buffDano = 0, buffDefesa = 0;             // de pratos, até dormir
    std::map<std::string, int> presenteDia;       // morador → dia do último presente
    std::map<std::string, int> carinhos;          // animal → dia do último carinho
    std::string rotuloCanteiro(int i) const;      // "Plantar Nabo", "Regar Trigo", "Colher Abóbora"...
    bool usarCanteiro(int i);                     // planta, rega ou colhe (o que couber)
    const CulturaDef* sementeDaEstacao() const;   // a cultura que dá para plantar hoje (a de mais sementes)
    bool pescando() const { return pesca_.ativa; }
    bool peixeMordendo() const { return pesca_.ativa && pesca_.mordeu; }
    glm::vec2 boiaPesca() const { return pesca_.boia; }
    bool podeCozinhar(const ReceitaDef& r) const { return inventario.tem(r.ingredientes); }
    bool cozinhar(const std::string& receita);
    bool comerPrato(const std::string& prato);
    bool temPrato() const;  // algum prato que cura no inventário (H come o melhor)
    std::string presenteParaDar(const std::string& npc) const;  // "" = nada que dê
    bool darPresente(const std::string& npc);
    int coracoesDe(const std::string& npc) { const Relacionamento* r = relacao(npc); return r ? r->coracoes() : 0; }
    bool fazerCarinho(entt::entity animal);
    void sincronizarAnimais();                    // tantos bichos quanto o galinheiro e o curral pedem (e os soltos do vilarejo)
    int sentinelasDesejadas() const;              // 1.25: quantas sentinelas andam agora (de dia, com soldados nos postos)

    // Fase 16: o castelo, as alas e o brasão da linhagem
    std::vector<std::string> alas;                // alas erguidas, na ordem em que subiram
    Brasao brasao;
    bool brasaoCriado = false;                    // o herdeiro já montou o próprio brasão
    const DadosCastelo& dadosCastelo() const { return dados_->castelo; }

    // Fase 17: a sorte da partida (jogo novo sorteia; o save guarda a de cada momento)
    void semear(uint32_t semente) { sementeBase_ = semente ? semente : 2026u, rng_.seed(sementeBase_); }
    uint32_t semente() const { return sementeBase_; }

    // Fase 18: o povo com nome e o clima
    std::vector<Habitante> povo;  // cada habitante além dos moradores com nome do npcs.json
    int proximoHabitante = 1;
    const Habitante* habitante(int id) const;
    std::vector<const Habitante*> parentes(const Habitante& h) const;  // a mesma família, sem a própria pessoa
    int moradoresComNome() const;                                     // os do npcs.json que moram aqui (o mercador não)
    bool desejoCumprido(const DesejoDef& d) const;                    // a condição vale hoje?
    const TempoDef& tempoDoDia(int dia) const;
    const TempoDef& tempoHoje() const { return tempoDoDia(relogio.dia); }
    const TempoDef& tempoAqui() const;  // o de hoje, ou céu limpo debaixo da terra
    void ajustarPovo(bool fome, std::vector<std::string>& notas);  // chegadas e partidas para bater com a população
    void gerarPovoInicial();  // jogo novo (depois de sortear a semente) e saves de antes do povo com nome

    // Fase 19: os povos vizinhos, a reputação do herdeiro e a intriga no conselho
    std::map<std::string, float> relacoes;  // facção → -100..100
    std::set<std::string> tratados;         // assinados
    Reputacao reputacao;
    std::map<std::string, int> desvios;     // conselheiro → ouro desviado (ainda não resolvido)
    std::string suspeito;                   // quem o caso do desvio acusa
    float relacaoCom(const std::string& faccao) const;
    std::string faixaCom(const std::string& faccao) const;  // "aliados", "neutros"...
    std::string podeAssinar(const std::string& tratado) const;  // "" = pode; senão o motivo
    bool assinarTratado(const std::string& tratado);
    bool romperTratado(const std::string& tratado);
    bool aceitarMissaoFaccao(const std::string& missao);
    EfeitosTratado efeitosTratados() const;
    void mudarRelacao(const std::string& faccao, float delta);
    int nivelCastelo() const;
    int vagasAlas() const;                        // quantas alas o nível do castelo permite (erguidas ou não)
    bool erguerAla(const std::string& id);
    EfeitosAla efeitosAlas() const;
    void definirBrasao(const Brasao& b);
    // O que falta para o próximo nível de uma construção ("" = nada: só os recursos)
    std::string requisitoProximoNivel(const BuildingData& b) const;
    void manhaDoPovo(std::vector<std::string>& notas);  // fase 18: desejos que se cumprem e quem desiste de esperar
    // Fase 19
    void iniciarFaccoes();
    void reagirAoMarco(const std::string& marco);  // o que cada povo e a reputação acham do que aconteceu
    void verificarFama();
    void noiteDasFaccoes(std::vector<std::string>& notas);
    void noiteDaIntriga(std::vector<std::string>& notas);
    void resolverDesvio(const std::string& opcao);

    // Fase 20: o mercado vivo e as encomendas do Corvin
    EstadoMercado mercado;
    bool corvinNaVila() const;
    std::vector<const BemDef*> bensNoMercado(bool corvin) const;  // o que aparece no painel (itens só se o herdeiro tiver)
    float precoHoje(const std::string& bem) const;                // uma unidade, hoje (sem a taxa)
    float taxaMercado(bool corvin) const;
    int precoCompraLote(const std::string& bem) const;
    int precoVendaLote(const std::string& bem, bool corvin = false) const;
    std::string podeNegociar(const std::string& bem, bool comprar, bool corvin = false) const;  // "" = pode; senão o motivo
    bool comprarNoMercado(const std::string& bem);
    bool venderNoMercado(const std::string& bem, bool corvin = false);
    std::string podeEncomendar(const std::string& encomenda) const;
    bool encomendar(const std::string& encomenda);
    int entregaEncomenda(const EncomendaFeita& f) const;  // primeiro dia em que pode chegar
    float tendencia(const std::string& bem, int dias = 7) const;  // fração: +0,12 = subiu 12%
    void reagirMercado(const std::string& marco);
    void manhaDoMercado(std::vector<std::string>& notas);
    // Fase 20: as ações das alas do castelo (festa, treino, empréstimo, decifrar)
    std::map<std::string, int> ultimaAcaoAla;  // ala → dia em que agiu pela última vez
    int guardaTreinada = 0;                    // soldados a mais na próxima horda
    int emprestimoVolta = 0, emprestimoValor = 0, emprestimoDia = 0;  // o que volta, o que foi emprestado e quando volta
    std::string podeAgirAla(const std::string& ala) const;  // "" = pode
    int diasParaAgir(const std::string& ala) const;         // 0 = pronta
    bool agirAla(const std::string& ala);
    bool recuperarMemoria();  // 1.17: o fragmento da Biblioteca
    void manhaDasAlas(std::vector<std::string>& notas);
    // 1.16: o golpe de espada (carregado = segurou o ataque: dano em dobro, mais alcance, empurra mais)
    void golpearComEspada(bool carregado = false);
    std::string efeitoArma() const;  // "queima", "atravessa" ou ""
    const InimigoDef* defInimigo(const std::string& tipo) const {
        const auto it = dados_->inimigos.find(tipo);
        return it == dados_->inimigos.end() ? nullptr : &it->second;
    }
    std::string acaoDoMorador(entt::entity e) const;  // 1.32: o que ele faz no lugar da rotina ("" = a caminho, conversando ou à toa)
    // Fase 21: a linhagem (família, casamento, filhos, tutores e sucessão com salto de anos)
    Linhagem linhagem;
    void iniciarLinhagem();  // jogo novo e saves de antes da família: o fundador, primeira geração
    const Membro& herdeiro() const;
    bool herdeira() const;  // 1.31: quem reina é mulher (pelo nome): escolhe a figura do herói
    EfeitosTracos efeitosHerdeiro() const;
    void aplicarTracos();  // a vida máxima de quem reina
    int afinidadeCom(const std::string& npc) const;
    std::string nomeConjuge(const ConjugeDef& c) const;
    std::string podeCasar(const std::string& conjuge) const;  // "" = pode; senão o motivo
    bool casar(const std::string& conjuge);
    bool definirTutor(int filho, const std::string& cargo);  // "" = sem tutor
    std::string podeSuceder(int filho) const;
    bool passarCoroa(int filho, bool natural = false);
    int maisVelho() const;  // o filho adulto e vivo mais velho de quem reina (0 = nenhum)
    int diasDeReinado() const { return relogio.dia - linhagem.inicioReinado; }
    int anoDoReino() const { return relogio.ano() + linhagem.anosSaltados; }
    void noiteDaLinhagem(std::vector<std::string>& notas);
    std::string crescer(Membro& m, bool silencioso = false);  // chega à maioridade: os dois traços; devolve a notícia
    // 1.37: o destino de quem não herdou a coroa (WorldIrmaos.cpp)
    struct DestinoPossivel {
        std::string id, nome, efeito, falta;  // falta: "" = pode
        bool vocacao = false, atual = false;
    };
    struct OpcaoDisputa {
        std::string id, nome, texto, falta;
    };
    std::vector<const Membro*> irmaosDoReinado() const;       // os irmãos adultos de quem reina
    const Membro* irmao(int id) const;                        // nulo se não for irmão de quem reina
    const Membro* irmaoEm(const std::string& destino) const;  // quem governa a aldeia, comanda a esquadra...
    bool vocacaoDoIrmao(const Membro& m, const std::string& tipo) const;
    float comandoDaEsquadra(int id) const;
    std::string podeDestinar(int membro, const std::string& destino) const;  // "" = pode
    std::vector<DestinoPossivel> destinosDe(int membro) const;
    std::string situacaoDoIrmao(const Membro& m) const;  // "governa Pedra Alta", "sem destino"
    bool destinar(int membro, const std::string& destino);
    std::vector<std::string> conferirDestinos();  // quem perdeu o lugar volta para casa
    void aliancaPorCasamento(const std::string& faccao, float ganho);
    void noiteDosIrmaos(std::vector<std::string>& notas);
    const Membro* pretendente() const;      // quem contesta a coroa agora
    const Membro* quemVaiContestar() const;  // se a coroa passasse hoje
    float apoioDoConselho() const;
    std::vector<OpcaoDisputa> opcoesDaDisputa() const;
    bool resolverDisputa(const std::string& opcao);
    // 1.39: a diplomacia (WorldDiplomacia.cpp): presentes, os conflitos entre os povos e o emissário na praça
    EstadoDiplomacia diplomacia;
    bool povoConhecido(const std::string& povo) const;  // elfos e tribos só aparecem com a estrada limpa
    std::vector<const FaccaoDef*> povosConhecidos() const;
    const ConflitoDef* conflitoAtual() const;
    std::string rivalNoConflito(const std::string& povo) const;  // "" = não está em guerra
    float vantagemDe(const std::string& povo) const;             // 0 a 1; 0,5 = empate
    ResultadoLuta lutaDoConflito(float forca) const;
    // "presente", "suprimentos", "mediar" ou "visitar"; "" = pode. Pessoal: na terra deles, com quem lidera (1.40)
    Custo custoNoPovo(const std::string& acao, bool pessoal = false) const;
    std::string podeAgirNoPovo(const std::string& acao, const std::string& povo, bool pessoal = false) const;
    bool agirNoPovo(const std::string& acao, const std::string& povo, bool pessoal = false);
    void noiteDosConflitos(std::vector<Noticia>& noticias);
    const TratadoDef* tratadoOferecido(const std::string& povo) const;
    const MotivoVisita* motivoDaVisita(const std::string& povo) const;
    void manhaDaVisita(std::vector<std::string>& notas);
    bool visitaHoje() const;
    Audiencia audiencia() const;
    std::string responderAudiencia(const std::string& opcao);  // o que o emissário responde ("" = não deu)
    void sincronizarEmissario();
    // 1.40: a visita à terra dos povos (WorldVisitas.cpp)
    const TerraPovoDef* terraAtual() const;  // nulo fora dela
    std::string regiaoDoPovo(const std::string& povo) const;
    std::string humorDoPovo(const std::string& povo) const;  // "guerra", "frio", "neutro" ou "amigo"
    std::string podeViajar(const std::string& povo) const;   // "" = pode
    bool viajar(const std::string& povo);
    void passarNaEstrada(int minutos);
    void falarComVizinho(entt::entity e);
    Audiencia audienciaDoLider(bool volta = false) const;    // volta: a conversa continua depois de uma resposta
    std::string responderAoLider(const std::string& opcao);  // "" = não deu
    std::string podeReceberBencao() const;
    void receberBencao();
    // Mundo vivo (1.14): aldeias vizinhas, caravanas, viajantes e a terra tomada que avança, longe do herdeiro
    EstadoMundo mundoVivo;
    void iniciarMundoVivo();
    bool mundoVivoAtivo() const;  // depois da estrada leste limpa
    float corrupcaoPerto(const AldeiaDef& a) const;
    std::string textoPedido(const PedidoAberto& p) const;
    Custo custoPedido(const PedidoAberto& p) const;
    std::string podeAtender(int pedido) const;  // "" = pode
    bool atenderPedido(int pedido);
    void ajudarAldeia(const PedidoAberto& p);  // o que muda quando a ajuda chega (paga em ouro ou pela Guarda)
    void noiteDoMundo(std::vector<std::string>& notas);
    void publicarNoticias(std::vector<Noticia> n, std::vector<std::string>& notas);
    // Guarda Real (1.15): até 3 esquadras do Quartel, com postos fora do castelo
    std::vector<Esquadra> esquadras;
    int proximaEsquadra = 1;
    bool guardaDisponivel() const;  // com o Quartel Real erguido
    Esquadra* esquadra(int id);
    BonusGuarda bonusGuarda(const Esquadra& e) const;
    float forcaDaEsquadra(const Esquadra& e) const;
    float forcaNoPosto(const std::string& posto) const;
    std::string podeFormar(const std::string& tipo) const;  // "" = pode
    bool formarEsquadra(const std::string& tipo);
    std::vector<std::string> postosPossiveis() const;
    std::string nomePosto(const std::string& posto) const;
    bool proximoPosto(int esquadra);
    bool definirPosto(int esquadra, const std::string& posto);
    Custo custoTreino(const Esquadra& e) const;
    Custo custoReforco(const Esquadra& e) const;
    bool treinarEsquadra(int esquadra);
    bool reforcarEsquadra(int esquadra);
    bool dispensarEsquadra(int esquadra);
    bool regiaoGuardada(const std::string& regiao) const;
    bool aldeiaProtegida(const std::string& aldeia) const;
    // 1.34: as ordens pelo mapa das Terras. Lugar: "valdren", "regiao:<id>", "aldeia:<id>" ou "povo:<id>"
    struct OrdemMapa {
        int pedido = -1;    // índice em mundoVivo.pedidos, ou...
        int esquadra = 0;   // ...a esquadra que vai para o posto
        std::string posto;
        bool aqui = false;  // já está nesse posto: a ordem chama de volta para a reserva
        std::string acao{};  // 1.39: "presente", "suprimentos" ou "mediar" (num lugar "povo:<id>")
    };
    std::vector<std::string> lugaresDoMapa() const;  // os que o herdeiro conhece, na ordem do mapa
    std::vector<OrdemMapa> ordensEm(const std::string& lugar) const;
    bool cumprirOrdem(const OrdemMapa& o, const std::string& lugar = "");
    ResultadoLuta previsaoNoPosto(const Esquadra& e, const std::string& posto) const;  // a conta da luta, se houver uma
    bool pedidoDeSocorro(const PedidoAberto& p) const;  // criaturas ou bandidos: a Guarda resolve sem ouro
    void noiteDaGuarda(std::vector<Noticia>& noticias);
    void recolherEsquadras(std::vector<Noticia>& noticias);  // desfaz as vazias; posto que sumiu volta para a reserva
    // 1.18: a Quinta Era, Coroa Eterna (o estado do reino depois do terceiro ato)
    std::string finalDaQueda() const;  // "aprisionar", "unir", "destruir" ou ""
    bool coroaEterna() const { return marcos.contains("era:coroa_eterna"); }
    const FinalCoroa* coroaAtual() const;  // nullptr antes da Coroa
    void noiteDaCoroa(std::vector<std::string>& notas);
    float forcaDoEco() const;  // 1.36: o que o eco ainda soma às hordas (some com três brasas vencidas)
    // 1.36: o chamado do reinado: um objetivo por reinado, depois da Coroa Eterna
    EstadoChamado chamado;
    std::vector<OpcaoChamado> chamadosOferecidos() const;  // até dois; vazio = já escolheu, ou não há mais nenhum
    bool aceitarChamado(const std::string& id);
    std::string objetivoDoChamado() const;  // o que falta fazer agora ("" = sem chamado)
    bool vocacaoPara(const std::string& id) const;  // um traço de quem reina combina com ele
    const BuildingData* obraDoTipo(const std::string& defId) const;
    bool brasaAcesa(const std::string& regiao) const;
    bool unindoPovos() const { return chamado.id == "unir" && !chamado.cumprido; }
    bool povoUnido(const std::string& faccao) const;
    int povosUnidos() const;
    const Custo& custoEmissario() const;
    std::string podeMandarEmissario(const std::string& faccao) const;  // "" = pode
    bool mandarEmissario(const std::string& faccao);
    // 1.38: o fim da dinastia (WorldDinastia.cpp): com três chamados cumpridos o eco se cala e o livro da família se abre
    EstadoDinastia dinastia;
    bool dinastiaCompleta() const;
    std::vector<const Membro*> reis() const;  // quem reinou, na ordem
    int inicioDoReinado(int n) const;         // o dia (0 = não se sabe)
    DinastiaAntiga estaDinastia() const;
    std::vector<PaginaHistoria> historiaDaDinastia() const;  // capa, um reinado por página e o fecho
    std::vector<std::string> reliquiasParaLevar() const;
    Heranca prepararHeranca(int antepassado, const std::string& reliquia) const;
    void fundarDinastia(const Heranca& h);  // só num reino recém-carregado
    std::vector<std::string> textoDaVolta() const;  // a abertura da nova dinastia

    const std::vector<ke::AABB>& obstaculos() const;  // fase 17: em cache (refeito só quando algo muda)
    std::vector<ke::AABB> calcularObstaculos() const;  // o cálculo completo, sem cache (os testes comparam os dois)
    void sujarObstaculos() const { obstaculosSujos_ = true; }
    ke::AABB caixaConstrucao(const BuildingData& b) const;
    glm::vec2 pontoPorta(const BuildingData& b) const;
    const BuildingDef* def(const BuildingData& b) const;
    // Fase 17: perguntas pelos dados, sem o id da construção no código
    const std::string& funcaoDe(const BuildingData& b) const;  // "" = comum
    const BuildingData* porFuncao(const std::string& funcao) const;
    float efeitoMaximo(const std::string& qual) const;  // o maior valor entre as construções prontas (nível de forja...)
    float efeitoTotal(const std::string& qual) const;   // a soma entre as construções prontas (dano das torres...)
    bool contaComoObra(const BuildingData& b) const;    // pronta, não é ruína e entra nas contas de obras
    glm::vec2 tamanhoPixels() const { return {mapa.largura() * mapa.ladoTile(), mapa.altura() * mapa.ladoTile()}; }

    ke::TileMap mapa;
    entt::registry reg;
    Kingdom reino;
    Jogador jogador;
    Inventory inventario;
    glm::vec2 spawn{0.0f};
    double tempoJogado = 0.0;
    Relogio relogio;
    std::map<std::string, glm::ivec2> locais;  // pontos das rotinas, em tiles
    EstadoReino estado;
    RelatorioDia ultimoRelatorio;  // da última noite
    // Fase 6
    std::string regiaoAtual = "vilarejo";
    std::map<std::string, InfoRegiao> regioes;
    Equipamento equip;
    std::map<std::string, EstadoMissao> missoes;  // começadas (ativas ou concluídas)
    std::map<std::string, int> abates;            // inimigos derrotados por tipo (desde sempre)
    std::set<std::string> visitadas;              // regiões já visitadas
    std::set<std::string> marcos;                 // acontecimentos únicos ("chefe_cavaleiro_caido")

private:
    bool lerMapa(const std::string& texto, InfoRegiao& info, std::string* erro);
    bool adicionarRegiao(const std::string& id, const std::string& texto, const nlohmann::json& j, std::string* erro);
    static InfoRegiao lerInfoRegiao(const std::string& id, const nlohmann::json& j);
    void criarInimigo(const std::string& tipo, glm::ivec2 tile);
    // 1.36: o chamado do reinado
    std::string esperaDaObra(const BuildingData& b) const;  // por que a grande obra não anda hoje ("" = pode, ou não é uma)
    void andouAObra(const BuildingData& b);
    float vidaDaBrasa() const;
    void despertarBrasa();
    void criarBrasa();  // no registro ativo
    void apagarBrasa(const std::string& regiao);
    void verificarUniao();
    void cumprirChamado(const std::string& como);
    void noiteDoChamado(std::vector<std::string>& notas);
    void novoReinadoSemChamado();
    void verificarDinastia();  // 1.38
    void atualizarInimigos(float dt, const std::vector<ke::AABB>& obst);
    void atualizarProjeteis(float dt);  // 1.16
    void atualizarBrasas(float dt);     // 1.16
    void atualizarQuedas(float dt);     // 1.32
    // 1.39
    void atualizarEmissario(float dt);
    void povoarTerra(const TerraPovoDef& t);
    void atualizarVizinhos(float dt);
    int contarHistorias(const std::string& povo) const;
    void limparArea(glm::ivec2 tile, glm::ivec2 tam);  // tira árvores, pedras e tochas de cima de um lugar reservado
    void montarObjetos(const nlohmann::json& j);       // "decoracoes", "enfeites" e "miudezas" do json da região
    void apoiarNoConflito(const std::string& povo, float ganho, float magoa);
    void enviarSuprimentos(const std::string& povo);
    void fecharConflito(const std::string& como);
    void ferirHeroi(int dano, glm::vec2 de);
    void verificarSaidas();
    void atualizarMissoes();
    void iniciarMissao(const MissaoDef& m);
    void criarObjeto(char c, int x, int y);
    void criarMoradores();
    void atualizarMoradores(float dt);
    void atualizarAldeoes(float dt);
    bool seguirCaminho(glm::vec2& pos, Movimento& mv, float dt);  // anda (com simulação simplificada se longe)
    entt::entity criarEntidadeConstrucao(const BuildingData& b);
    void caminharPara(entt::entity e, glm::ivec2 destino);
    glm::ivec2 destinoDe(entt::entity e, const ItemRotina& item) const;
    bool tileBloqueado(int x, int y);
    const GameData& dados() const { return *dados_; }
    AlvoInteracao procurarAlvo() const;
    void executar(const AlvoInteracao& a);
    // Fase 9
    void verificarTitulos(bool silencioso);
    void atualizarPistas();       // fragmentos visíveis na região ativa (os já lidos somem)
    void reconstruirCronicas();   // save antigo: páginas do que já tinha acontecido
    int contarObrasProntas(bool tipos) const;
    // Fase 10
    void atualizarMeteorito();  // a estrela caída na noite de meteoros (some no dia seguinte)
    void notasDaManha(int ontem);
    int avisoEvento_ = 0, avisoFestival_ = 0;  // dia em que já foi anunciado
    // Fase 11
    void atualizarEspeciais();    // altar (cara de corrompido ou purificado), entulho e enfeites da região transformada
    void noiteDasRegioes(std::vector<std::pair<std::string, int>>& producao, std::vector<std::string>& notas);
    void receberItem(const std::string& item);
    void anunciarTransformacao(const std::string& regiao);
    // Fase 12
    void noiteDoConselho(std::vector<std::string>& notas);
    Relacionamento* relacao(const std::string& npc);  // o morador pode estar em qualquer registro
    // Fase 13
    entt::entity criarInimigoEm(const std::string& tipo, glm::vec2 pos);
    void derrotarInimigo(entt::entity e);  // ouro, abates, Crônicas; some do mapa
    void atualizarDefesa(float dt);    // torres, soldados e o fim da batalha
    void atualizarSoldados(float dt);
    void terminarBatalha();
    void resolverHordaSemHeroi(const std::string& motivo);
    void saquear(glm::vec2 onde);      // uma criatura chegou à praça
    void manhaDaDefesa();              // avisos de horda e o conserto do Mestre das Obras
    int danoTorres() const;
    int soldadosDosPostos() const;
    // Fase 14
    void manhaDaGuilda(std::vector<std::string>& notas);
    void voltaDaExpedicao(std::vector<std::string>& notas);
    // Fase 15
    void criarCanteiros();
    void atualizarCanteiros();         // o visual de cada canteiro conforme o estado
    void atualizarAnimais(float dt);
    void atualizarSentinelas(float dt);  // 1.25
    void noiteDoCotidiano(int ontem, std::vector<std::pair<std::string, int>>& variacoes, std::vector<std::string>& notas);
    void iniciarPesca(glm::vec2 ponto);
    void atualizarPesca(float dt, const EntradaMundo& in);
    struct Pesca {
        bool ativa = false, mordeu = false;
        float espera = 0.0f, janela = 0.0f;
        glm::vec2 boia{0.0f};
    } pesca_;
    bool batalha_ = false;
    int vencidasNaBatalha_ = 0, saquesNaBatalha_ = 0;
    std::map<std::string, float> recargaTorre_;  // id da torre → segundos até a próxima flecha

    const GameData* dados_ = nullptr;
    AlvoInteracao alvo_;
    std::vector<EventoJogo> eventos_;
    float bufferInteragir_ = 0.0f;
    bool desmaioPendente_ = false;
    std::vector<uint8_t> bloqueio_;  // grade do A* (tile sólido ou com obstáculo); vazia = refazer
    std::mt19937 rng_{2026};        // determinístico: os testes repetem igual
    uint32_t sementeBase_ = 2026;   // fase 17: a sorte desta partida (vai para o save)
    mutable std::vector<ke::AABB> obstaculosCache_;
    mutable size_t assinaturaObstaculos_ = 0;
    mutable bool obstaculosSujos_ = true;
    struct RegiaoGuardada {
        ke::TileMap mapa;
        entt::registry reg;
    };
    std::map<std::string, RegiaoGuardada> guardadas_;  // regiões fora de cena
    std::string prefixoIds_;        // "floresta:" ao carregar outra região (ids únicos no save)
    glm::vec3 luzTochas_{1.0f, 0.6f, 0.3f};  // 1.20: cor das tochas da região sendo carregada
    bool semColeta_ = false;                 // 1.40: na terra dos povos não se corta nem se quebra nada
    std::vector<std::string> arvores_;       // 1.23: sprites das árvores da região sendo carregada (vazio = as três de sempre)
    std::vector<std::pair<std::string, glm::vec2>> animaisSoltos_;  // 1.25: bichos soltos do vilarejo (não produzem nem comem)
    std::vector<std::pair<glm::vec2, glm::vec2>> vigias_;           // 1.25: os dois pontos de cada ronda das sentinelas
    bool derrotaPendente_ = false;
    glm::ivec2 centroReino_{32, 16};  // de onde a onda das eras parte
    int eraAnunciada_ = 0;          // última era anunciada (para avisar só na virada)
};

uint32_t hashTile(int x, int y);

}
