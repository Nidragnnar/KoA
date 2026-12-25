// Parte do World: a diplomacia (1.39): presentes, os conflitos entre os povos e os emissários que vêm à praça
#include "Game/World/WorldInterno.h"

namespace koa {

using namespace interno;

namespace {

// "25 de comida e 1 de cristal"
std::string porExtenso(const GameData& d, const Custo& c) {
    std::string t;
    size_t k = 0;
    for (const auto& [r, q] : c) {
        std::string nome = d.nomeRecurso(r);
        if (!nome.empty() && nome[0] >= 'A' && nome[0] <= 'Z') nome[0] = static_cast<char>(nome[0] - 'A' + 'a');
        t += std::format("{}{} de {}", k == 0 ? "" : k + 1 == c.size() ? " e " : ", ", q, nome);
        ++k;
    }
    return t;
}

Custo vezes(const Custo& c, float k) {
    Custo r;
    for (const auto& [id, q] : c)
        if (const int n = static_cast<int>(std::ceil(q * k)); n > 0) r[id] = n;
    return r;
}

Custo somar(Custo a, const Custo& b) {
    for (const auto& [id, q] : b) a[id] += q;
    return a;
}

}

bool World::povoConhecido(const std::string& povoId) const {
    const FaccaoDef* f = dados().faccoes.faccao(povoId);
    return f && (f->requer.empty() || marcos.contains(f->requer));
}

std::vector<const FaccaoDef*> World::povosConhecidos() const {
    std::vector<const FaccaoDef*> v;
    for (const FaccaoDef& f : dados().faccoes.faccoes)
        if (povoConhecido(f.id)) v.push_back(&f);
    return v;
}

// ---------- os conflitos ----------

const ConflitoDef* World::conflitoAtual() const { return dados_ ? dados().diplomacia.conflito(diplomacia.conflito.id) : nullptr; }

std::string World::rivalNoConflito(const std::string& povoId) const {
    const ConflitoDef* c = conflitoAtual();
    return !c ? "" : c->a == povoId ? c->b : c->b == povoId ? c->a : "";
}

// De 0 a 1, quanto a balança pende para este povo
float World::vantagemDe(const std::string& povoId) const {
    const ConflitoDef* c = conflitoAtual();
    if (!c) return 0.5f;
    return std::clamp(0.5f + (c->a == povoId ? 1.0f : -1.0f) * diplomacia.conflito.balanca / 200.0f, 0.0f, 1.0f);
}

void World::apoiarNoConflito(const std::string& povoId, float ganho, float magoa) {
    mudarRelacao(povoId, ganho);
    mudarRelacao(rivalNoConflito(povoId), -magoa);
    diplomacia.conflito.apoio = povoId;
}

// 1.40: em pessoa, na terra deles, a paz custa menos
Custo World::custoNoPovo(const std::string& acao, bool pessoal) const {
    const DadosDiplomacia& d = dados().diplomacia;
    return acao == "presente" ? d.presente : acao == "suprimentos" ? d.suprimentos : acao != "mediar" ? Custo{} : pessoal ? vezes(d.mediar, d.mediarPessoal) : d.mediar;
}

std::string World::podeAgirNoPovo(const std::string& acao, const std::string& povoId, bool pessoal) const {
    const DadosDiplomacia& d = dados().diplomacia;
    if (!povoConhecido(povoId)) return "Ninguém com esse nome.";
    if (acao == "visitar") return podeViajar(povoId);
    if (acao == "presente") {
        if (relacaoCom(povoId) >= 100.0f) return "Não há como gostarem mais de Valdren.";
        if (const auto it = diplomacia.presenteDia.find(povoId); it != diplomacia.presenteDia.end())
            if (const int f = it->second + d.intervaloPresente - relogio.dia; f > 0) return std::format("Outro presente em {} dia{}.", f, f == 1 ? "" : "s");
        return inventario.tem(d.presente) ? "" : "Faltam recursos.";
    }
    const std::string rival = rivalNoConflito(povoId);
    if (rival.empty()) return "Não estão em conflito.";
    if (acao == "suprimentos") {
        if (diplomacia.conflito.suprimentosDia == relogio.dia) return "Uma carroça já partiu hoje.";
        return inventario.tem(d.suprimentos) ? "" : "Faltam recursos.";
    }
    if (acao == "mediar") {
        for (const std::string& p : {povoId, rival})
            if (relacaoCom(p) < d.requerMediar) return std::format("Pede relação {:.0f} com os dois ({}: {:.0f}).", d.requerMediar, dados().faccoes.faccao(p)->lar, relacaoCom(p));
        return inventario.tem(custoNoPovo(acao, pessoal)) ? "" : "Faltam recursos.";
    }
    return "Ordem desconhecida.";
}

bool World::agirNoPovo(const std::string& acao, const std::string& povoId, bool pessoal) {
    if (acao == "visitar") return viajar(povoId);
    auto aviso = [&](const std::string& cor, const std::string& t) { eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, cor, "", 0, t}); };
    if (const std::string falta = podeAgirNoPovo(acao, povoId, pessoal); !falta.empty()) {
        aviso("", falta);
        return false;
    }
    const DadosDiplomacia& d = dados().diplomacia;
    const FaccaoDef& f = *dados().faccoes.faccao(povoId);
    if (acao == "presente") {
        inventario.pagar(d.presente);
        diplomacia.presenteDia[povoId] = relogio.dia;
        const float ganho = pessoal ? d.presentePessoal : d.ganhoPresente;
        mudarRelacao(povoId, ganho);
        aviso("bom", std::format("{} {} o presente (+{:.0f} de relação).", f.inicio(), f.singular() ? "recebeu" : "receberam", ganho));
    } else if (acao == "suprimentos") {
        inventario.pagar(d.suprimentos);
        enviarSuprimentos(povoId);
        aviso("bom", std::format("Os suprimentos partiram: {} {} com mais força.", f.comArtigo(), f.singular() ? "luta" : "lutam"));
    } else {
        inventario.pagar(custoNoPovo(acao, pessoal));
        const std::string rival = rivalNoConflito(povoId);
        mudarRelacao(povoId, d.relacaoMediar);
        mudarRelacao(rival, d.relacaoMediar);
        reputacao.justica = std::clamp(reputacao.justica + d.justicaMediar, -100.0f, 100.0f);
        verificarFama();
        aviso("bom", std::format("Valdren sentou {} e {} à mesma mesa. As armas foram guardadas.", f.comArtigo(), dados().faccoes.faccao(rival)->comArtigo()));
        marcar("mediou:" + diplomacia.conflito.id, conflitoAtual()->nome);
        fecharConflito("Valdren mediou a paz");
    }
    verificarUniao();
    return true;
}

void World::enviarSuprimentos(const std::string& povoId) {
    const DadosDiplomacia& d = dados().diplomacia;
    const ConflitoDef* c = conflitoAtual();
    if (!c) return;
    apoiarNoConflito(povoId, d.relacaoSuprimentos, d.magoaSuprimentos);
    diplomacia.conflito.suprimentosDia = relogio.dia;
    diplomacia.conflito.balanca = std::clamp(diplomacia.conflito.balanca + (c->a == povoId ? 1.0f : -1.0f) * d.balancaSuprimentos, -100.0f, 100.0f);
}

// Guarda o fim nas Crônicas e chama de volta quem lutava
void World::fecharConflito(const std::string& como) {
    const ConflitoDef* c = conflitoAtual();
    if (!c) return;
    marcar("conflito:" + c->id, c->nome + ": " + como);
    diplomacia.ultimoConflito = c->id;
    diplomacia.proximoConflito = relogio.dia + dados().diplomacia.intervalo;
    diplomacia.conflito = {};
    for (Esquadra& e : esquadras)
        if (e.posto.starts_with("guerra:")) e.posto = "reserva";
}

ResultadoLuta World::lutaDoConflito(float forca) const {
    const ConflitoDef* c = conflitoAtual();
    return lutaNaRegiao(dados().guarda, forca, c ? c->forca / std::max(0.01f, dados().guarda.ameaca) : 0.0f);
}

void World::noiteDosConflitos(std::vector<Noticia>& noticias) {
    if (!mundoVivoAtivo()) return;
    const DadosDiplomacia& d = dados().diplomacia;
    const DadosFaccoes& df = dados().faccoes;
    EstadoConflito& e = diplomacia.conflito;
    if (diplomacia.proximoConflito == 0) diplomacia.proximoConflito = relogio.dia + d.primeiro;
    if (e.id.empty()) {
        if (relogio.dia < diplomacia.proximoConflito) return;
        std::vector<const ConflitoDef*> podem;
        for (const ConflitoDef& c : d.conflitos) {
            if (!povoConhecido(c.a) || !povoConhecido(c.b) || c.id == diplomacia.ultimoConflito) continue;
            if (chamado.contar("unir") > 0 && povoUnido(c.a) && povoUnido(c.b)) continue;  // a paz que um reinado construiu se mantém
            podem.push_back(&c);
        }
        if (podem.empty()) return;
        const ConflitoDef& c = *podem[static_cast<size_t>(sorteMundo(sementeBase_, relogio.dia, "conflito") * podem.size()) % podem.size()];
        e = {c.id, relogio.dia, relogio.dia + d.dura, 0.0f, "", 0};
        noticias.push_back({8, std::format("{} e {} pegaram em armas: {} (R: Terras)", df.faccao(c.a)->inicio(), df.faccao(c.b)->comArtigo(), c.causa)});
        return;
    }
    const ConflitoDef* c = conflitoAtual();
    if (!c) {  // os dados mudaram: o conflito não existe mais
        e = {};
        return;
    }
    // Quem luta ao lado de um povo: a conta aparece, e o outro não esquece
    for (Esquadra& q : esquadras) {
        if (!q.posto.starts_with("guerra:") || q.soldados <= 0) continue;
        const std::string lado = q.posto.substr(7);
        if (lado != c->a && lado != c->b) continue;
        if (e.apoio != lado) apoiarNoConflito(lado, d.relacaoApoio, d.magoaApoio);
        const ResultadoLuta r = lutaDoConflito(forcaDaEsquadra(q));
        q.soldados = std::max(0, q.soldados - r.perdas);
        e.balanca += (lado == c->a ? 1.0f : -1.0f) * (r.vitoria ? d.vitoria : d.derrota);
        noticias.push_back({5, std::format("{} lutou ao lado {}: força {:.0f} contra {:.0f}, {}{}.", q.nome, df.faccao(lado)->de(), r.forca, r.ameaca, r.vitoria ? "vitória" : "recuo",
                                           r.perdas ? std::format(" ({} baixa{})", r.perdas, r.perdas > 1 ? "s" : "") : "")});
    }
    e.balanca = std::clamp(e.balanca + (sorteMundo(sementeBase_, relogio.dia, "balanca") * 2.0f - 1.0f) * d.sorte, -100.0f, 100.0f);
    if (relogio.dia < e.fim && std::abs(e.balanca) < 100.0f) return;
    // O fim
    if (std::abs(e.balanca) < d.decide) {
        noticias.push_back({7, std::format("{}: ninguém venceu. {} e {} acertaram uma trégua.", c->nome, df.faccao(c->a)->inicio(), df.faccao(c->b)->comArtigo())});
        fecharConflito("ninguém venceu, e os dois lados voltaram para casa");
        return;
    }
    const std::string venceu = e.balanca > 0 ? c->a : c->b, perdeu = e.balanca > 0 ? c->b : c->a, apoio = e.apoio;
    if (apoio == venceu) mudarRelacao(venceu, d.fimVenceu), mudarRelacao(perdeu, -d.fimContra);
    if (apoio == perdeu) mudarRelacao(perdeu, d.fimPerdeu), mudarRelacao(venceu, -d.fimContra);
    for (const AldeiaDef& a : dados().mundo.aldeias)
        if (EstadoAldeia& al = mundoVivo.aldeias[a.id]; !al.sumiu && a.faccao == perdeu) al.prosperidade = std::max(0.0f, al.prosperidade - d.prejuizo);
    const FaccaoDef& v = *df.faccao(venceu);
    noticias.push_back({8, std::format("{}: {} {}{}.", c->nome, v.comArtigo(), v.singular() ? "venceu" : "venceram",
                                       apoio == venceu ? ", e não vão esquecer quem ajudou" : apoio == perdeu ? ", apesar da ajuda de Valdren" : "")});
    fecharConflito(v.comArtigo() + (v.singular() ? " venceu" : " venceram"));
}

// ---------- os emissários na praça ----------

const TratadoDef* World::tratadoOferecido(const std::string& povoId) const {
    for (const TratadoDef& t : dados().faccoes.tratados)
        if (t.faccao == povoId && !tratados.contains(t.id) && relacaoCom(povoId) >= t.requer) return &t;
    return nullptr;
}

// O primeiro motivo da lista que cabe a este povo hoje
const MotivoVisita* World::motivoDaVisita(const std::string& povoId) const {
    const auto ultima = diplomacia.ultimaVisita.find(povoId);
    for (const MotivoVisita& m : dados().diplomacia.motivos) {
        bool cabe = m.quando == "sempre";
        if (m.quando == "primeira") cabe = !marcos.contains("recebeu:" + povoId);
        if (m.quando == "conflito") cabe = !rivalNoConflito(povoId).empty() && diplomacia.conflito.apoio.empty() &&
                                           (ultima == diplomacia.ultimaVisita.end() || ultima->second < diplomacia.conflito.inicio);  // pede uma vez por conflito
        if (m.quando == "hostil") cabe = relacaoCom(povoId) <= -30.0f;
        if (m.quando == "tratado") cabe = tratadoOferecido(povoId) != nullptr;
        if (m.quando == "amigo") cabe = relacaoCom(povoId) >= 25.0f;
        if (cabe && sorteMundo(sementeBase_, relogio.dia, m.id + povoId) < m.sorte) return &m;
    }
    return nullptr;
}

void World::manhaDaVisita(std::vector<std::string>& notas) {
    const DadosDiplomacia& d = dados().diplomacia;
    EstadoVisita& v = diplomacia.visita;
    if (!v.povo.empty() && v.dia < relogio.dia) {
        if (const FaccaoDef* f = dados().faccoes.faccao(v.povo); f && !v.ouvida) {
            mudarRelacao(v.povo, -d.ignorar);
            notas.push_back(std::format("O emissário {} esperou o dia todo e foi embora sem ser recebido (-{:.0f} de relação).", f->de(), d.ignorar));
        }
        v = {};
    }
    if (!mundoVivoAtivo()) return;
    if (diplomacia.proximaVisita == 0) diplomacia.proximaVisita = relogio.dia + d.primeiraVisita;
    if (relogio.dia < diplomacia.proximaVisita || !v.povo.empty()) return;
    // Quem está em guerra e ainda pode pedir ajuda vem antes; depois, quem não aparece há mais tempo
    std::string quem;
    float melhor = 1e9f;
    for (const FaccaoDef* f : povosConhecidos()) {
        const MotivoVisita* m = motivoDaVisita(f->id);
        if (!m) continue;
        const auto it = diplomacia.ultimaVisita.find(f->id);
        const float nota = (m->quando == "conflito" ? -1000.0f : 0.0f) + (it == diplomacia.ultimaVisita.end() ? 0 : it->second) + sorteMundo(sementeBase_, relogio.dia, "visita" + f->id) * 0.9f;
        if (nota < melhor) melhor = nota, quem = f->id;
    }
    if (quem.empty()) return;
    v = {quem, motivoDaVisita(quem)->id, relogio.dia, false};
    diplomacia.ultimaVisita[quem] = relogio.dia;
    diplomacia.proximaVisita = relogio.dia + d.aCada;
    notas.push_back(std::format("Um emissário {} vem à praça hoje. Fale com ele até as {} horas.", dados().faccoes.faccao(quem)->de(), d.sai / 60));
}

bool World::visitaHoje() const { return !diplomacia.visita.povo.empty() && diplomacia.visita.dia == relogio.dia; }

Audiencia World::audiencia() const {
    Audiencia a;
    const DadosDiplomacia& d = dados().diplomacia;
    const MotivoVisita* m = d.motivo(diplomacia.visita.motivo);
    const FaccaoDef* f = dados().faccoes.faccao(diplomacia.visita.povo);
    if (!m || !f || !visitaHoje()) return a;
    const TratadoDef* t = tratadoOferecido(f->id);
    const FaccaoDef* rival = dados().faccoes.faccao(rivalNoConflito(f->id));
    const std::map<std::string, std::string> valores{{"povo", f->comArtigo()}, {"do_povo", f->de()}, {"lider", f->lider}, {"rival", rival ? rival->comArtigo() : ""},
                                                     {"tratado", t ? t->nome : ""}, {"efeito", t ? textoTratado(t->efeitos) : ""},
                                                     {"pede", porExtenso(dados(), f->pede)}, {"oferta", porExtenso(dados(), f->oferta)},
                                                     {"causa", conflitoAtual() ? conflitoAtual()->causa : ""}};
    a.povo = f->id;
    a.nome = "Emissário " + f->de();
    a.retrato = "emissario_" + f->id;
    a.texto = concorda(frases(preencher(m->falaDe(f->id), valores)));
    a.respondida = diplomacia.visita.ouvida;
    for (const OpcaoVisita& o : m->opcoes) {
        OpcaoAudiencia x;
        x.id = o.id;
        x.nome = preencher(o.nome, valores);
        x.resposta = concorda(frases(preencher(o.resposta, valores)));
        x.custo = somar(o.custo, vezes(f->pede, o.custoPovo));
        float relacao = o.relacao;
        if (o.acao == "tratado" && t) x.custo = somar(x.custo, t->custo), relacao += 5.0f;
        if (o.acao == "suprimentos") x.custo = somar(x.custo, d.suprimentos), relacao += d.relacaoSuprimentos;
        auto junta = [&](const std::string& s) { x.efeito += (x.efeito.empty() ? "" : ", ") + s; };
        if (o.ofertaPovo) junta("+" + porExtenso(dados(), f->oferta));
        if (relacao != 0.0f) junta(std::format("{:+.0f} de relação", relacao));
        if (o.acao == "suprimentos" && rival) junta(std::format("-{:.0f} com {}", d.magoaSuprimentos, rival->comArtigo()));
        if (o.felicidade != 0.0f) junta(std::format("{:+.0f} de felicidade", o.felicidade));
        if (x.efeito.empty()) x.efeito = "nada muda";
        if (o.acao == "tratado" && !t) x.falta = "O acordo não vale mais.";
        else if (o.acao == "suprimentos" && !rival) x.falta = "O conflito já acabou.";
        else if (o.seguranca > resumo().seguranca) x.falta = std::format("Pede segurança {} (hoje {}).", o.seguranca, resumo().seguranca);
        else if (!inventario.tem(x.custo)) x.falta = "Faltam recursos.";
        a.opcoes.push_back(std::move(x));
    }
    return a;
}

// Devolve a resposta do emissário ("" = não deu)
std::string World::responderAudiencia(const std::string& opcao) {
    const Audiencia a = audiencia();
    const auto it = std::ranges::find(a.opcoes, opcao, &OpcaoAudiencia::id);
    if (a.respondida || it == a.opcoes.end()) return "";
    if (!it->falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, it->falta});
        return "";
    }
    const OpcaoVisita& o = *dados().diplomacia.motivo(diplomacia.visita.motivo)->opcao(opcao);
    const FaccaoDef& f = *dados().faccoes.faccao(a.povo);
    if (o.acao == "tratado") {
        if (const TratadoDef* t = tratadoOferecido(a.povo); !t || !assinarTratado(t->id)) return "";  // o custo dele sai aqui
        mudarRelacao(a.povo, o.relacao);
    } else {
        inventario.pagar(it->custo);
        if (o.acao == "suprimentos") enviarSuprimentos(a.povo);
        mudarRelacao(a.povo, o.relacao);
    }
    if (o.ofertaPovo)
        for (const auto& [r, q] : f.oferta) inventario.adicionar(r, q);
    estado.felicidade = std::clamp(estado.felicidade + o.felicidade, 0.0f, 100.0f);
    reputacao.justica = std::clamp(reputacao.justica + o.justica, -100.0f, 100.0f);
    reputacao.generosidade = std::clamp(reputacao.generosidade + o.generosidade, -100.0f, 100.0f);
    verificarFama();
    diplomacia.visita.ouvida = true;
    marcar("recebeu:" + a.povo, f.comArtigo());
    verificarUniao();
    return it->resposta;
}

// Põe o emissário no vilarejo (ou tira): de manhã ele vem pela estrada leste; quem carrega o jogo mais tarde já o acha na praça
void World::sincronizarEmissario() {
    if (!noVilarejo()) return;
    const DadosDiplomacia& d = dados().diplomacia;
    const bool aqui = visitaHoje() && relogio.minutos >= d.chega && relogio.minutos < d.sai && !emBatalha();
    std::vector<entt::entity> v;
    for (auto [e, m] : reg.view<Emissario>().each())
        if (!aqui || m.povo != diplomacia.visita.povo) v.push_back(e);
    for (const entt::entity e : v) reg.destroy(e);
    if (!aqui || !reg.view<Emissario>().empty()) return;
    const auto e = reg.create();
    const bool cedo = relogio.minutos < d.chega + 45;
    const glm::ivec2 t = cedo ? d.entrada : d.lugar;
    reg.emplace<Posicao>(e, glm::vec2{t.x * LADO + LADO / 2.0f, t.y * LADO + 12.0f});
    reg.emplace<Movimento>(e).velocidade = 36.0f;
    reg.emplace<Emissario>(e, diplomacia.visita.povo, false);
    if (cedo) caminharPara(e, d.lugar);
}

void World::atualizarEmissario(float dt) {
    const DadosDiplomacia& d = dados().diplomacia;
    if (reg.view<Emissario>().empty()) {
        if (visitaHoje() && relogio.minutos >= d.chega && relogio.minutos < d.chega + 45) sincronizarEmissario();
        return;
    }
    entt::entity foi = entt::null;
    for (auto [e, p, mv, m] : reg.view<Posicao, Movimento, Emissario>().each()) {
        if (!m.saindo && (relogio.minutos >= d.sai || !visitaHoje() || emBatalha())) {
            m.saindo = true;
            caminharPara(e, d.entrada);
        }
        if (!mv.caminho.empty()) seguirCaminho(p.v, mv, dt);
        else if (m.saindo) foi = e;
        else if (mv.andando) mv.andando = false, mv.dir = Direcao::Baixo;
    }
    if (foi != entt::null) reg.destroy(foi);
}

}
