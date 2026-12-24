// Parte do World: o fim da dinastia (1.38): o eco que se cala, o livro da família e a herança que funda outra
#include "Game/World/WorldInterno.h"

namespace koa {

using namespace interno;

namespace {

std::string plural(int n, const std::string& um, const std::string& varios) { return std::format("{} {}", n, n == 1 ? um : varios); }

std::string juntar(const std::vector<std::string>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) s += (i == 0 ? "" : i + 1 == v.size() ? " e " : ", ") + v[i];
    return s;
}

// O que merece estar no livro, do mais ao menos lembrado (o começo do marco)
constexpr const char* FEITOS[] = {"escolha:chama_final:", "era:coroa_eterna", "era:3", "castelo_n4", "disputa:", "escolha:sacerdotisa:", "purificou:floresta",
                                  "escolha:golem_cinzas:", "chefe_cavaleiro_caido", "era:2", "fama:", "castelo_n3", "conselho_formado", "era:1", "faccao_aliada:",
                                  "horda:1", "construiu:guilda", "ajudou_aldeia:", "castelo_n2", "casa_reconstruida", "ala:", "tratado:", "chegada"};
constexpr size_t FEITOS_POR_PAGINA = 4;

}

bool World::dinastiaCompleta() const { return marcos.contains("dinastia:completa"); }

void World::verificarDinastia() {
    if (!coroaEterna() || dinastiaCompleta() || static_cast<int>(chamado.feitos.size()) < dados().dinastia.chamados) return;
    marcar("dinastia:completa");
}

std::vector<const Membro*> World::reis() const {
    std::vector<const Membro*> v;
    for (const Membro& m : linhagem.membros)
        if (m.reinou > 0) v.push_back(&m);
    std::ranges::sort(v, {}, &Membro::reinou);
    return v;
}

// O dia em que o reinado começou (0 = ninguém anotou)
int World::inicioDoReinado(int n) const {
    if (n == linhagem.reinado) return linhagem.inicioReinado;
    if (n == 1) return 1;
    const auto it = std::ranges::find(cronicas, std::format("sucessao:{}", n), &EntradaCronica::marco);
    return it == cronicas.end() ? 0 : it->dia;
}

DinastiaAntiga World::estaDinastia() const {
    const auto v = reis();
    return {v.empty() ? herdeiro().nome : v.front()->nome, herdeiro().nome, finalDaQueda(), linhagem.reinado, relogio.dia, anoDoReino()};
}

std::vector<PaginaHistoria> World::historiaDaDinastia() const {
    std::vector<PaginaHistoria> livro;
    const DinastiaAntiga casa = estaDinastia();
    // A capa
    PaginaHistoria capa;
    capa.titulo = "A casa de " + casa.fundador;
    capa.linhas.push_back(std::format("{} em {}, das cinzas à Quinta Era.", plural(casa.reinados, "reinado", "reinados"), plural(casa.anos, "ano", "anos")));
    if (!dinastia.antes.empty()) {
        const DinastiaAntiga& a = dinastia.antes.back();
        capa.linhas.push_back(std::format("É a {}ª dinastia de Valdren. Antes dela reinou a casa de {}, por {}.", dinastia.numero, a.fundador, plural(a.reinados, "reinado", "reinados")));
    }
    livro.push_back(std::move(capa));
    // Uma página por reinado
    for (const Membro* rei : reis()) {
        PaginaHistoria p;
        p.rei = rei->id;
        p.titulo = rei->nome;
        const bool atual = rei->id == linhagem.atual, ela = mulher(*rei);
        const int inicio = inicioDoReinado(rei->reinou), fim = atual ? relogio.dia : inicioDoReinado(rei->reinou + 1);
        p.periodo = std::format("{}º reinado", rei->reinou);
        if (inicio > 0 && fim >= inicio) p.periodo += std::format(", do dia {} ao {}", inicio, fim);
        if (const auto it = std::ranges::find(chamado.feitos, rei->reinou, &ChamadoFeito::reinado); it != chamado.feitos.end()) {
            p.chamado = it->id;
            p.alvo = it->alvo;
            const std::string onde = it->id == "cacar" ? nomeRegiao(it->alvo) : it->id == "obra" && dados().construcoes.contains(it->alvo) ? dados().construcoes.at(it->alvo).nivel(dados().construcoes.at(it->alvo).nivelMax())->nome : "";
            const ChamadoDef* c = dados().chamados.chamado(it->id);
            p.linhas.push_back("O chamado: " + (c ? c->nome : it->id) + (onde.empty() ? "" : " (" + onde + ")") + ".");
        }
        if (const Membro* c = linhagem.membro(rei->conjuge)) p.linhas.push_back((ela ? "Casada com " : "Casado com ") + c->nome + ".");
        if (const auto filhos = linhagem.filhosDe(rei->id); !filhos.empty()) {
            std::vector<std::string> nomes;
            for (const Membro* f : filhos) nomes.push_back(f->nome);
            p.linhas.push_back((nomes.size() > 1 ? "Filhos: " : mulher(*filhos.front()) ? "Filha: " : "Filho: ") + juntar(nomes) + ".");
        }
        // Os irmãos que serviram neste reinado
        for (const Membro& m : linhagem.membros) {
            if (rei->genitor == 0 || m.genitor != rei->genitor || m.id == rei->id || m.destino.empty()) continue;
            const std::string tipo = m.destino.substr(0, m.destino.find(':')), alvo = m.destino.substr(std::min(m.destino.size(), m.destino.find(':') + 1));
            const AldeiaDef* al = tipo == "aldeia" ? dados().mundo.aldeia(alvo) : nullptr;
            const FaccaoDef* fc = tipo == "faccao" ? dados().faccoes.faccao(alvo) : nullptr;
            p.linhas.push_back(m.nome + (al               ? " governou " + al->nome
                                         : fc             ? " casou-se longe: " + fc->nome
                                         : tipo == "esquadra" ? std::string(" comandou uma esquadra")
                                         : tipo == "exilio"   ? std::string(" partiu para o exílio")
                                                              : std::string(" correu as estradas pela guilda")) + ".");
        }
        // O que as Crônicas guardaram: os feitos mais lembrados, na ordem em que aconteceram
        std::vector<const EntradaCronica*> feitos;
        for (const char* f : FEITOS)
            for (const EntradaCronica& c : cronicas)
                if (feitos.size() < FEITOS_POR_PAGINA && c.reinado == rei->reinou && c.marco.starts_with(f)) feitos.push_back(&c);
        std::ranges::sort(feitos);  // apontam para as Crônicas, que já estão em ordem (até dentro do mesmo dia)
        for (const EntradaCronica* c : feitos) p.linhas.push_back(c->texto);
        livro.push_back(std::move(p));
    }
    // O fecho
    PaginaHistoria fecho;
    fecho.titulo = "O que ficou";
    int abatidos = 0;
    for (const auto& [tipo, n] : abates) abatidos += n;
    fecho.linhas.push_back(std::format("{}, {}, {} e {} nas Crônicas.", plural(contarObrasProntas(false), "obra de pé", "obras de pé"), plural(estado.populacao, "morador", "moradores"),
                                       plural(abatidos, "criatura vencida", "criaturas vencidas"), plural(static_cast<int>(cronicas.size()), "página", "páginas")));
    if (const auto it = dados().dinastia.fechos.find(casa.final); it != dados().dinastia.fechos.end()) fecho.linhas.push_back(it->second);
    livro.push_back(std::move(fecho));
    return livro;
}

std::vector<std::string> World::reliquiasParaLevar() const {
    std::vector<std::string> v;
    for (const EstadoReliquia& r : reliquias)
        if (!dados().dinastia.naoLevar.contains(r.id)) v.push_back(r.id);
    return v;
}

Heranca World::prepararHeranca(int antepassado, const std::string& reliquia) const {
    const Membro* m = linhagem.membro(antepassado);
    if (!m || m->reinou == 0) m = &herdeiro();
    Heranca h{m->nome, m->tracos, "", false, brasao, brasaoCriado, dinastia.numero + 1, dinastia.antes};
    if (const auto levar = reliquiasParaLevar(); std::ranges::find(levar, reliquia) != levar.end()) {
        h.reliquia = reliquia;
        h.purificada = estadoReliquia(reliquia)->purificada;
    }
    h.antes.push_back(estaDinastia());
    return h;
}

// Num reino recém-carregado: quem volta tem outro nome, outros traços e a herança da família
void World::fundarDinastia(const Heranca& h) {
    Membro& f = *linhagem.membro(linhagem.atual);
    f.nome = h.nome;
    f.tracos = h.tracos;
    aplicarTracos();
    jogador.vida = jogador.vidaMax;
    dinastia = {h.numero, "", h.antes};
    brasao = dados().castelo.validar(h.brasao);
    brasaoCriado = h.brasaoCriado;
    if (dados().guilda.reliquia(h.reliquia) && !estadoReliquia(h.reliquia)) {
        dinastia.reliquia = h.reliquia;
        reliquias.push_back({h.reliquia, true, true, h.purificada});
    }
    // A primeira página já concorda com quem chegou
    cronicas.clear();
    marcos.erase("chegada");
    marcar("chegada", "", true);
    marcar(std::format("dinastia:{}", h.numero), h.antes.empty() ? h.nome : h.antes.back().fundador, true);
}

std::vector<std::string> World::textoDaVolta() const {
    const DadosDinastia& d = dados().dinastia;
    const ReliquiaDef* r = dados().guilda.reliquia(dinastia.reliquia);
    const std::map<std::string, std::string> valores{{"nome", herdeiro().nome}, {"casa", dinastia.antes.empty() ? "" : dinastia.antes.back().fundador}, {"reliquia", r ? r->nome : ""}};
    std::vector<std::string> v;
    for (const std::string& t : d.volta) v.push_back(preencher(concorda(t), valores));
    if (r) v.push_back(preencher(d.voltaReliquia, valores) + " " + textoEfeitos(r->efeitos) + ".");
    return v;
}

}
