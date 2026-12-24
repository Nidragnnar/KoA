// Parte do World: o chamado do reinado (1.36): a brasa do eco, a grande obra e a união dos povos
#include "Game/World/WorldInterno.h"

namespace koa {

using namespace interno;

namespace {
const Custo VAZIO;
}

bool World::vocacaoPara(const std::string& id) const {
    const ChamadoDef* c = dados().chamados.chamado(id);
    return c && temVocacao(*c, herdeiro().tracos);
}

const BuildingData* World::obraDoTipo(const std::string& defId) const {
    const auto it = std::ranges::find(reino.construcoes, defId, &BuildingData::defId);
    return it == reino.construcoes.end() ? nullptr : &*it;
}

std::vector<OpcaoChamado> World::chamadosOferecidos() const {
    const DadosChamados& d = dados().chamados;
    if (!coroaEterna() || !chamado.id.empty()) return {};
    std::vector<OpcaoChamado> v;
    bool metade = false;
    if (chamado.contar("cacar") < d.ecoFim && !dinastiaCompleta()) {  // a brasa acorda onde a terra está mais escura
        const BrasaDef* melhor = nullptr;
        float pior = -1.0f;
        for (const BrasaDef& b : d.brasas) {
            if (chamado.fez("cacar", b.regiao)) continue;
            const auto it = estadoRegioes.find(b.regiao);
            if (const float c = it == estadoRegioes.end() ? 40.0f : it->second.corrupcao; c > pior) pior = c, melhor = &b;
        }
        if (melhor) v.push_back({"cacar", melhor->regiao});
    }
    {  // a obra que ficou pela metade; senão, a próxima que ninguém começou
        std::string alvo;
        for (const std::string& o : d.obras) {
            const BuildingData* b = obraDoTipo(o);
            if (b && b->level < dados().construcoes.at(o).nivelMax()) {
                alvo = o, metade = true;
                break;
            }
            if (!b && alvo.empty()) alvo = o;
        }
        if (!alvo.empty()) v.push_back({"obra", alvo});
    }
    if (chamado.contar("unir") == 0) v.push_back({"unir", ""});
    return melhoresChamados(d, std::move(v), herdeiro().tracos, finalDaQueda(), chamado, metade);
}

bool World::aceitarChamado(const std::string& id) {
    const auto opcoes = chamadosOferecidos();
    const auto it = std::ranges::find(opcoes, id, &OpcaoChamado::id);
    if (it == opcoes.end()) return false;
    chamado.id = it->id;
    chamado.alvo = it->alvo;
    chamado.inicio = relogio.dia;
    chamado.proximo = relogio.dia;
    chamado.cumprido = false;
    chamado.oferecido = linhagem.reinado;
    if (id == "obra") marcar("grande_obra:" + chamado.alvo, "", true);  // libera a obra no menu
    if (id == "cacar") despertarBrasa();
    eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "bom", "", 0, "Chamado aceito: " + objetivoDoChamado()});
    if (id == "unir") verificarUniao();  // quem já governa em paz com todos cumpre na hora
    return true;
}

// O que falta fazer agora, numa linha
std::string World::objetivoDoChamado() const {
    if (chamado.id.empty()) return "";
    const DadosChamados& d = dados().chamados;
    if (chamado.cumprido) return "Cumprido. As Crônicas vão lembrar deste reinado.";
    if (chamado.id == "cacar") {
        const BrasaDef* b = d.brasa(chamado.alvo);
        return b ? std::format("Vença {} ({}).", dados().inimigos.at(b->inimigo).nome, nomeRegiao(b->regiao)) : "";
    }
    if (chamado.id == "obra") {
        const BuildingDef& o = dados().construcoes.at(chamado.alvo);
        const std::string nome = o.nivel(o.nivelMax())->nome;
        const BuildingData* b = obraDoTipo(chamado.alvo);
        if (!b) return std::format("{}: escolha o lugar no menu de obras.", nome);
        if (!b->constructed) return std::format("{}: em obras até amanhã.", nome);
        if (const int f = chamado.proximo - relogio.dia; f > 0) return std::format("{}: etapa {} de {}, a próxima em {} dia{}.", nome, b->level, o.nivelMax(), f, f == 1 ? "" : "s");
        return std::format("{}: erga a etapa {} de {}.", nome, b->level + 1, o.nivelMax());
    }
    return std::format("Povos em paz com Valdren: {} de {}.", povosUnidos(), dados().faccoes.faccoes.size());
}

std::string World::esperaDaObra(const BuildingData& b) const {
    const DadosChamados& d = dados().chamados;
    if (std::ranges::find(d.obras, b.defId) == d.obras.end()) return "";
    if (chamado.id != "obra" || chamado.alvo != b.defId || chamado.cumprido) return "Só um reinado chamado para esta obra pode continuá-la.";
    if (const int f = chamado.proximo - relogio.dia; f > 0) return std::format("Os mestres pedem mais {} dia{}.", f, f == 1 ? "" : "s");
    return "";
}

void World::andouAObra(const BuildingData& b) {
    if (chamado.id != "obra" || chamado.alvo != b.defId || chamado.cumprido) return;
    const DadosChamados& d = dados().chamados;
    chamado.proximo = relogio.dia + (vocacaoPara("obra") ? d.esperaVocacao : d.espera);
    if (b.level >= dados().construcoes.at(b.defId).nivelMax()) cumprirChamado(b.name + " ficou de pé");
}

// ---------- a brasa do eco ----------

float World::vidaDaBrasa() const {
    const DadosChamados& d = dados().chamados;
    return (1.0f + d.vidaPorCaca * chamado.contar("cacar")) * (vocacaoPara("cacar") ? d.vidaVocacao : 1.0f);
}

bool World::brasaAcesa(const std::string& regiao) const { return chamado.id == "cacar" && !chamado.cumprido && chamado.alvo == regiao; }

// Põe a criatura na região (ativa ou guardada); de manhã, renascerInimigos faz o mesmo
void World::despertarBrasa() {
    if (chamado.id != "cacar" || chamado.cumprido) return;
    if (regiaoAtual == chamado.alvo) {
        criarBrasa();
    } else if (const auto it = guardadas_.find(chamado.alvo); it != guardadas_.end()) {
        std::swap(reg, it->second.reg);
        criarBrasa();
        std::swap(reg, it->second.reg);
    }
}

void World::criarBrasa() {
    const BrasaDef* b = dados().chamados.brasa(chamado.alvo);
    if (!b) return;
    for (auto [e, i] : reg.view<const Inimigo>().each())
        if (i.tipo == b->inimigo) return;
    const entt::entity e = criarInimigoEm(b->inimigo, {b->tile.x * LADO + LADO / 2.0f, b->tile.y * LADO + 12.0f});
    Inimigo& i = reg.get<Inimigo>(e);
    i.vida = i.vidaMax = static_cast<int>(std::round(i.vidaMax * vidaDaBrasa()));
    reg.emplace<Luz>(e, glm::vec3{1.0f, 0.5f, 0.18f}, 58.0f, glm::vec2{0.0f, -12.0f});
}

float World::forcaDoEco() const {
    const DadosChamados& d = dados().chamados;
    if (dinastiaCompleta()) return 0.0f;  // 1.38: o eco se calou
    return coroaEterna() ? dados().coroa.ecoForca * std::max(0.0f, 1.0f - static_cast<float>(chamado.contar("cacar")) / d.ecoFim) : 0.0f;
}

// ---------- a união dos povos ----------

bool World::povoUnido(const std::string& faccao) const {
    return relacaoCom(faccao) >= dados().chamados.relacao &&
           std::ranges::any_of(tratados, [&](const std::string& t) { const TratadoDef* x = dados().faccoes.tratado(t); return x && x->faccao == faccao; });
}

int World::povosUnidos() const {
    return static_cast<int>(std::ranges::count_if(dados().faccoes.faccoes, [&](const FaccaoDef& f) { return povoUnido(f.id); }));
}

const Custo& World::custoEmissario() const { return dados_ ? dados().chamados.custoEmissario : VAZIO; }

std::string World::podeMandarEmissario(const std::string& faccao) const {
    if (chamado.id != "unir" || chamado.cumprido) return "Só no chamado para unir os povos.";
    if (!dados().faccoes.faccao(faccao)) return "Ninguém com esse nome.";
    if (relacaoCom(faccao) >= 100.0f) return "Não há como gostarem mais de Valdren.";
    if (const int f = chamado.proximo - relogio.dia; f > 0) return std::format("O emissário volta em {} dia{}.", f, f == 1 ? "" : "s");
    if (!inventario.tem(custoEmissario())) return "Faltam recursos.";
    return "";
}

bool World::mandarEmissario(const std::string& faccao) {
    if (const std::string falta = podeMandarEmissario(faccao); !falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, falta});
        return false;
    }
    const DadosChamados& d = dados().chamados;
    inventario.pagar(custoEmissario());
    const float ganho = vocacaoPara("unir") ? d.ganhoVocacao : d.ganho;
    mudarRelacao(faccao, ganho);
    chamado.proximo = relogio.dia + d.intervalo;
    eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "bom", "", 0,
                        std::format("O emissário foi bem recebido: +{:.0f} de relação com {}.", ganho, dados().faccoes.faccao(faccao)->nome)});
    verificarUniao();
    return true;
}

void World::verificarUniao() {
    if (chamado.id != "unir" || chamado.cumprido || povosUnidos() < static_cast<int>(dados().faccoes.faccoes.size())) return;
    cumprirChamado("os três povos sentaram-se à mesma mesa");
}

// ---------- o fim do chamado ----------

void World::cumprirChamado(const std::string& como) {
    if (chamado.id.empty() || chamado.cumprido) return;
    const DadosChamados& d = dados().chamados;
    chamado.cumprido = true;
    chamado.feitos.push_back({chamado.id, chamado.alvo, linhagem.reinado});
    if (chamado.id == "cacar") {
        inventario.adicionar("ouro", d.ouroCaca);
        if (const auto it = estadoRegioes.find(chamado.alvo); it != estadoRegioes.end()) it->second.corrupcao = std::min(it->second.corrupcao, d.corrupcaoDepois);
    }
    const std::string cena = chamado.id == "cacar" ? "regiao_" + chamado.alvo : chamado.id == "unir" ? "conselho" : "era_3";
    eventos_.push_back({EventoJogo::Tipo::Cartao, jogador.pos, cena, dados().chamados.chamado(chamado.id)->nome, 0, "Chamado cumprido"});
    marcar(std::format("chamado:{}", linhagem.reinado), como);
    marcar("chamado_cumprido", "", true);
    verificarDinastia();  // 1.38: o terceiro fecha o livro
}

// De manhã: a paz pode ter chegado sozinha (um tratado, a fama); e a brasa lembra que está acesa
void World::noiteDoChamado(std::vector<std::string>& notas) {
    verificarUniao();
    verificarDinastia();
    if (chamado.id == "cacar" && !chamado.cumprido && (relogio.dia - chamado.inicio) % 7 == 0)
        notas.push_back(std::format("{}: a brasa do eco continua acesa.", nomeRegiao(chamado.alvo)));
}

// A coroa passou: o que não foi cumprido se perde, e o novo reinado escolhe o seu
void World::novoReinadoSemChamado() {
    if (!chamado.id.empty() && !chamado.cumprido) {
        ultimoRelatorio.notas.push_back(std::format("O chamado do reinado anterior ficou por cumprir: {}.", dados().chamados.chamado(chamado.id)->nome));
        if (chamado.id == "cacar") apagarBrasa(chamado.alvo);
    }
    chamado.id.clear();
    chamado.alvo.clear();
    chamado.cumprido = false;
}

void World::apagarBrasa(const std::string& regiao) {
    const BrasaDef* b = dados().chamados.brasa(regiao);
    if (!b) return;
    auto apagar = [&](entt::registry& r) {
        std::vector<entt::entity> v;
        for (auto [e, i] : r.view<const Inimigo>().each())
            if (i.tipo == b->inimigo) v.push_back(e);
        r.destroy(v.begin(), v.end());
    };
    apagar(reg);
    for (auto& [id, g] : guardadas_) apagar(g.reg);
}

}