// Parte do World: as visitas à terra dos povos (1.40): a viagem pelo mapa das Terras, a conversa com quem lidera,
// o povo que anda por lá e o lugar que dá uma bênção
#include "Game/World/WorldInterno.h"

namespace koa {

using namespace interno;

const TerraPovoDef* World::terraAtual() const {
    const auto it = regioes.find(regiaoAtual);
    return it == regioes.end() || it->second.terra.povo.empty() ? nullptr : &it->second.terra;
}

std::string World::regiaoDoPovo(const std::string& povoId) const {
    for (const auto& [id, r] : regioes)
        if (r.terra.povo == povoId && !povoId.empty()) return id;
    return "";
}

// Como o povo vê Valdren: escolhe as falas de quem lidera e de quem passa
std::string World::humorDoPovo(const std::string& povoId) const {
    if (!rivalNoConflito(povoId).empty()) return "guerra";
    const float r = relacaoCom(povoId);
    return r >= 25.0f ? "amigo" : r <= -10.0f ? "frio" : "neutro";
}

// ---------- a viagem ----------

std::string World::podeViajar(const std::string& povoId) const {
    const DadosDiplomacia& d = dados().diplomacia;
    if (!mundoVivoAtivo() || !povoConhecido(povoId) || regiaoDoPovo(povoId).empty()) return "Não há caminho até lá.";
    if (!noVilarejo()) return "Só se parte de Valdren.";
    if (emBatalha() || hordaDia == relogio.dia) return "A horda vem hoje: Valdren precisa de você.";
    if (relogio.minutos >= d.partidaAte) return std::format("Tarde demais: parta antes das {} horas.", d.partidaAte / 60);
    if (relacaoCom(povoId) <= d.relacaoVisita) return "Eles não abrem a porta a Valdren. Mande um presente.";
    return "";
}

bool World::viajar(const std::string& povoId) {
    if (const std::string falta = podeViajar(povoId); !falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, falta});
        return false;
    }
    const std::string id = regiaoDoPovo(povoId);
    const TerraPovoDef& t = regioes.at(id).terra;
    relogio.minutos += static_cast<float>(t.viagem);
    entrarRegiao(id, t.chegada, Direcao::Cima);
    return true;
}

// A estrada de volta também leva tempo, mas não faz ninguém desmaiar no caminho
void World::passarNaEstrada(int minutos) {
    relogio.minutos = std::max(relogio.minutos, std::min(relogio.minutos + static_cast<float>(minutos), Relogio::FIM_DIA - 30.0f));
}

// ---------- quem mora lá ----------

// Na carga da região (já em cena): quem lidera, quem passeia e o lugar da bênção
void World::povoarTerra(const TerraPovoDef& t) {
    const auto l = reg.create();
    reg.emplace<Posicao>(l, baseTile(t.lider.x, t.lider.y));
    reg.emplace<Colisor>(l, glm::vec2{6, 4}, glm::vec2{0, -3});
    reg.emplace<LiderPovo>(l, t.povo);
    const auto b = reg.create();
    reg.emplace<Posicao>(b, baseTile(t.lugar.tile.x, t.lugar.tile.y));
    reg.emplace<Interativo>(b, "bencao");
    for (int i = 0; i < t.gente && !t.pontos.empty(); ++i) {
        const glm::ivec2 p = t.pontos[static_cast<size_t>(i) % t.pontos.size()];
        const auto e = reg.create();
        reg.emplace<Posicao>(e, glm::vec2{p.x * LADO + LADO / 2.0f, p.y * LADO + 12.0f});
        reg.emplace<Movimento>(e).velocidade = 28.0f;
        reg.emplace<Vizinho>(e, t.povo, i % 3, 1.0f + i * 1.3f);
    }
}

void World::atualizarVizinhos(float dt) {
    const TerraPovoDef* t = terraAtual();
    if (!t || t->pontos.empty()) return;
    std::uniform_int_distribution<size_t> qual(0, t->pontos.size() - 1);
    std::uniform_real_distribution<float> espera(3.0f, 9.0f);
    const bool noite = relogio.minutos >= 21 * 60;
    for (auto [e, p, mv, v] : reg.view<Posicao, Movimento, Vizinho>().each()) {
        v.falando = std::max(0.0f, v.falando - dt);
        v.dormindo = noite && v.falando <= 0.0f;  // de noite todos se recolhem
        if (v.dormindo || v.falando > 0.0f) {
            mv.andando = false;
            continue;
        }
        if (mv.caminho.empty()) {
            mv.andando = false;
            v.espera -= dt;
            if (v.espera > 0.0f) continue;
            v.espera = espera(rng_);
            caminharPara(e, t->pontos[qual(rng_)]);
            continue;
        }
        seguirCaminho(p.v, mv, dt);
    }
}

// E em quem passa: uma frase num balão, conforme a relação (ou a guerra)
void World::falarComVizinho(entt::entity e) {
    const TerraPovoDef* t = terraAtual();
    if (!t) return;
    Vizinho& v = reg.get<Vizinho>(e);
    const auto it = t->falas.find(humorDoPovo(t->povo));
    if (it == t->falas.end() || it->second.empty()) return;
    v.fala = concorda(it->second[static_cast<size_t>(v.conversas++ + v.tom + relogio.dia) % it->second.size()]);
    v.falando = 2.5f + v.fala.size() * 0.045f;
    auto& mv = reg.get<Movimento>(e);
    mv.caminho.clear();
    mv.andando = false;
    mv.dir = olharPara(jogador.pos - reg.get<Posicao>(e).v);
}

// ---------- a bênção do lugar ----------

std::string World::podeReceberBencao() const {
    const TerraPovoDef* t = terraAtual();
    const DadosDiplomacia& d = dados().diplomacia;
    if (!t) return "Não há nada aqui.";
    if (relacaoCom(t->povo) < d.requerBencao) return std::format("Só para amigos (relação {:.0f}).", d.requerBencao);
    if (const auto it = diplomacia.bencaoDia.find(t->povo); it != diplomacia.bencaoDia.end())
        if (const int f = it->second + d.intervaloBencao - relogio.dia; f > 0) return std::format("De novo em {} dia{}.", f, f == 1 ? "" : "s");
    return "";
}

void World::receberBencao() {
    const TerraPovoDef* t = terraAtual();
    if (!t) return;
    if (const std::string falta = podeReceberBencao(); !falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, t->lugar.nome + ": " + falta});
        return;
    }
    const LugarTerraDef& l = t->lugar;
    diplomacia.bencaoDia[t->povo] = relogio.dia;
    if (l.cura) jogador.vida = jogador.vidaMax;
    buffDano = std::max(buffDano, l.dano);  // não se soma ao de um prato: vale o maior
    buffDefesa = std::max(buffDefesa, l.defesa);
    estado.felicidade = std::clamp(estado.felicidade + l.felicidade, 0.0f, 100.0f);
    for (const auto& [r, q] : l.ganha) {
        inventario.adicionar(r, q);
        eventos_.push_back({EventoJogo::Tipo::Ganhou, baseTile(l.tile.x, l.tile.y), "bencao", r, q});
    }
    eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "bom", "", 0, concorda(l.texto)});
    marcar("bencao:" + t->povo, l.nome);
}

// ---------- quem lidera ----------

Audiencia World::audienciaDoLider(bool volta) const {
    Audiencia a;
    const TerraPovoDef* t = terraAtual();
    const FaccaoDef* f = t ? dados().faccoes.faccao(t->povo) : nullptr;
    if (!f) return a;
    const DadosDiplomacia& d = dados().diplomacia;
    const FaccaoDef* rival = dados().faccoes.faccao(rivalNoConflito(f->id));
    const std::map<std::string, std::string> valores{{"rival", rival ? rival->comArtigo() : ""}, {"causa", conflitoAtual() ? conflitoAtual()->causa : ""}};
    a.povo = f->id;
    a.lider = true;
    a.nome = frases(f->lider);
    a.retrato = "lider_" + f->id;
    const std::string quando = volta ? "volta" : !marcos.contains("conheceu:" + f->id) ? "primeira" : humorDoPovo(f->id);
    a.texto = concorda(frases(preencher(t->dizLider(quando), valores)));
    auto junta = [&](const char* id, std::string nome, Custo custo, std::string efeito, const char* resposta, std::string falta) {
        if (falta.empty() && !inventario.tem(custo)) falta = "Faltam recursos.";
        a.opcoes.push_back({id, std::move(nome), std::move(efeito), std::move(falta), concorda(frases(preencher(t->dizLider(resposta), valores))), std::move(custo)});
    };
    const auto falou = diplomacia.conversaDia.find(f->id);
    const bool hoje = falou != diplomacia.conversaDia.end() && falou->second == relogio.dia;
    junta("historia", "Ouvir uma história", {}, std::format("{:+.0f} de relação", d.ganhoConversa), "", hoje ? "Já se ouviu uma hoje." : "");
    if (!t->historias.empty()) a.opcoes.back().resposta = concorda(t->historias[static_cast<size_t>(contarHistorias(f->id)) % t->historias.size()]);
    junta("presente", "Entregar um presente em mãos", custoNoPovo("presente", true), std::format("{:+.0f} de relação", d.presentePessoal), "presente", podeAgirNoPovo("presente", f->id, true));
    if (const TratadoDef* tr = tratadoOferecido(f->id)) junta("tratado", "Assinar " + tr->nome, tr->custo, textoTratado(tr->efeitos), "tratado", podeAssinar(tr->id));
    if (rival) junta("mediar", std::format("Mediar a paz com {}", rival->comArtigo()), custoNoPovo("mediar", true), std::format("{:+.0f} de relação com os dois", d.relacaoMediar), "mediar", podeAgirNoPovo("mediar", f->id, true));
    junta("adeus", "Despedir-se", {}, "nada muda", "adeus", "");
    return a;
}

int World::contarHistorias(const std::string& povoId) const {
    int n = 0;
    while (marcos.contains(std::format("historia:{}:{}", povoId, n))) ++n;
    return n;
}

// Devolve a resposta de quem lidera ("" = não deu)
std::string World::responderAoLider(const std::string& opcao) {
    const Audiencia a = audienciaDoLider();
    const auto it = std::ranges::find(a.opcoes, opcao, &OpcaoAudiencia::id);
    if (it == a.opcoes.end()) return "";
    if (!it->falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, it->falta});
        return "";
    }
    if (opcao == "historia") {
        diplomacia.conversaDia[a.povo] = relogio.dia;
        marcar(std::format("historia:{}:{}", a.povo, contarHistorias(a.povo)), "", true);
        mudarRelacao(a.povo, dados().diplomacia.ganhoConversa);
        verificarUniao();
    } else if (opcao == "presente" || opcao == "mediar") {
        if (!agirNoPovo(opcao, a.povo, true)) return "";
    } else if (opcao == "tratado") {
        const TratadoDef* t = tratadoOferecido(a.povo);
        if (!t || !assinarTratado(t->id)) return "";
        verificarUniao();
    }
    marcar("conheceu:" + a.povo, a.nome);
    return it->resposta;
}

}
