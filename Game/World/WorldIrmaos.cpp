// Parte do World: o destino de quem não herda a coroa (aldeias, esquadras, vizinhos, guilda), a mágoa e a disputa na sucessão (versão 1.37)
#include "Game/World/WorldInterno.h"

namespace koa {

using namespace interno;

namespace {

std::string tipoDe(const std::string& destino) { return destino.substr(0, destino.find(':')); }
std::string alvoDe(const std::string& destino) {
    const size_t i = destino.find(':');
    return i == std::string::npos ? "" : destino.substr(i + 1);
}

// "30 de comida, 60 de ouro"
std::string textoCusto(const GameData& d, const Custo& c) {
    std::string s;
    for (const auto& [r, q] : c) {
        std::string nome = d.nomeRecurso(r);
        if (!nome.empty() && nome[0] >= 'A' && nome[0] <= 'Z') nome[0] += 'a' - 'A';
        s += (s.empty() ? "" : ", ") + std::format("{} de {}", q, nome);
    }
    return s;
}

}

std::vector<const Membro*> World::irmaosDoReinado() const {
    std::vector<const Membro*> v;
    const Membro& h = herdeiro();
    if (h.genitor == 0) return v;  // o fundador não tem irmãos
    for (const Membro& m : linhagem.membros)
        if (m.genitor == h.genitor && m.id != h.id && m.vivo && m.adulto) v.push_back(&m);
    return v;
}

const Membro* World::irmao(int id) const {
    for (const Membro* m : irmaosDoReinado())
        if (m->id == id) return m;
    return nullptr;
}

const Membro* World::irmaoEm(const std::string& destino) const {
    if (!dados_) return nullptr;
    for (const Membro* m : irmaosDoReinado())
        if (m->destino == destino) return m;
    return nullptr;
}

bool World::vocacaoDoIrmao(const Membro& m, const std::string& tipo) const {
    const auto it = dados().linhagem.irmaos.vocacoes.find(tipo);
    return it != dados().linhagem.irmaos.vocacoes.end() &&
           std::ranges::any_of(m.tracos, [&](const std::string& t) { return std::ranges::find(it->second, t) != it->second.end(); });
}

// O bônus de quem comanda: vale em qualquer posto da esquadra
float World::comandoDaEsquadra(int id) const {
    const Membro* m = irmaoEm("esquadra:" + std::to_string(id));
    const DadosIrmaos& d = dados().linhagem.irmaos;
    return !m ? 0.0f : vocacaoDoIrmao(*m, "esquadra") ? d.comandoVocacao : d.comando;
}

std::string World::podeDestinar(int membro, const std::string& destino) const {
    const Membro* m = irmao(membro);
    if (!m) return "Só irmãos de quem reina.";
    const DadosIrmaos& d = dados().linhagem.irmaos;
    const std::string tipo = tipoDe(destino), alvo = alvoDe(destino);
    if (tipoDe(m->destino) == "faccao") return "Casou e vive longe de Valdren.";
    // O lugar existe?
    if (tipo == "aldeia") {
        if (!mundoVivoAtivo()) return "Limpe a estrada leste.";
        const auto it = mundoVivo.aldeias.find(alvo);
        if (it == mundoVivo.aldeias.end() || !dados().mundo.aldeia(alvo)) return "Aldeia desconhecida.";
        if (it->second.sumiu) return "Foi abandonada.";
    } else if (tipo == "esquadra") {
        if (std::ranges::none_of(esquadras, [&](const Esquadra& e) { return std::to_string(e.id) == alvo; })) return "Forme uma esquadra (U).";
    } else if (tipo == "faccao") {
        if (!dados().faccoes.faccao(alvo) || !povoConhecido(alvo)) return "Ninguém com esse nome.";
    } else if (tipo == "guilda") {
        if (nivelGuilda() == 0) return "Construa a guilda.";
    } else {
        return "Destino desconhecido.";
    }
    if (const Membro* outro = tipo == "guilda" ? nullptr : irmaoEm(destino); outro && outro->id != membro) return "Já é de " + outro->nome + ".";
    if (!m->destino.empty())
        if (const int f = m->desde + d.esperaTroca - relogio.dia; f > 0) return std::format("Troca em {} dia{}.", f, f == 1 ? "" : "s");
    if (tipo == "faccao") {
        if (const float r = relacaoCom(alvo); r < d.relacaoMin) return std::format("Pede relação {:.0f} (hoje {:.0f}).", d.relacaoMin, r);
        if (!inventario.tem(d.festa)) return "Faltam recursos.";
    }
    return "";
}

std::vector<World::DestinoPossivel> World::destinosDe(int membro) const {
    std::vector<DestinoPossivel> v;
    const Membro* m = irmao(membro);
    if (!m) return v;
    const DadosIrmaos& d = dados().linhagem.irmaos;
    auto por = [&](const std::string& id, std::string nome, std::string efeito) {
        const bool atual = m->destino == id;
        v.push_back({id, std::move(nome), std::move(efeito), atual ? "" : podeDestinar(membro, id), vocacaoDoIrmao(*m, tipoDe(id)), atual});
    };
    const bool va = vocacaoDoIrmao(*m, "aldeia"), ve = vocacaoDoIrmao(*m, "esquadra"), vf = vocacaoDoIrmao(*m, "faccao"), vg = vocacaoDoIrmao(*m, "guilda");
    const std::string governo = std::format("+{:.1f} de prosperidade por noite; {} de ouro a cada {} dias", va ? d.prosperidadeVocacao : d.prosperidade,
                                            va ? d.tributoVocacao : d.tributo, d.tributoDias);
    if (!mundoVivoAtivo()) por("aldeia:", "Governar uma aldeia", governo);
    else
        for (const AldeiaDef& a : dados().mundo.aldeias) por("aldeia:" + a.id, "Governar " + a.nome, governo);
    const std::string comando = std::format("A esquadra luta com {:.0f}% a mais de força", (ve ? d.comandoVocacao : d.comando) * 100.0f);
    if (esquadras.empty()) por("esquadra:", "Comandar uma esquadra", comando);
    for (const Esquadra& e : esquadras) por("esquadra:" + std::to_string(e.id), "Comandar " + e.nome, comando);
    const std::string festa = textoCusto(dados(), d.festa);
    for (const FaccaoDef* f : povosConhecidos())
        por("faccao:" + f->id, "Casamento: " + f->nome,
            std::format("+{:.0f} de relação, que não esfria mais; para sempre ({})", vf ? d.relacaoVocacao : d.relacao, festa));
    por("guilda", "Entrar na guilda",
        std::format("Viaja {} dias por vez: ouro, relíquia ({:.0f}%) ou ferimento", d.viagem, (vg ? d.chanceReliquiaVocacao : d.chanceReliquia) * 100.0f));
    return v;
}

std::string World::situacaoDoIrmao(const Membro& m) const {
    const std::string tipo = tipoDe(m.destino), alvo = alvoDe(m.destino);
    const bool ela = mulher(m);
    const int dias = std::max(1, m.proximo - relogio.dia);
    if (tipo == "aldeia")
        if (const AldeiaDef* a = dados().mundo.aldeia(alvo)) return "governa " + a->nome;
    if (tipo == "esquadra")
        for (const Esquadra& e : esquadras)
            if (std::to_string(e.id) == alvo) return "comanda " + e.nome;
    if (tipo == "faccao")
        if (const FaccaoDef* f = dados().faccoes.faccao(alvo)) return (ela ? "casada, vive com " : "casado, vive com ") + f->nome;
    if (tipo == "guilda") return std::format("{} ({} dia{})", m.ferido ? (ela ? "voltou ferida da estrada" : "voltou ferido da estrada") : "viaja pela guilda", dias, dias == 1 ? "" : "s");
    return "sem destino";
}

// Um casamento com um povo vizinho: ele vira família; o rival não gosta
void World::aliancaPorCasamento(const std::string& faccao, float ganho) {
    mudarRelacao(faccao, ganho);
    for (const auto& [a, b, perda] : dados().faccoes.rivais) {
        if (faccao == a) mudarRelacao(b, -perda);
        if (faccao == b) mudarRelacao(a, -perda);
    }
}

bool World::destinar(int membro, const std::string& destino) {
    const Membro* antes = irmao(membro);
    if (antes && antes->destino == destino) return false;  // já está lá
    if (const std::string falta = podeDestinar(membro, destino); !falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, falta});
        return false;
    }
    const DadosIrmaos& d = dados().linhagem.irmaos;
    Membro& m = *linhagem.membro(membro);
    const std::string tipo = tipoDe(destino), alvo = alvoDe(destino);
    m.destino = destino;
    m.desde = relogio.dia;
    m.ferido = false;
    m.proximo = tipo == "aldeia" ? relogio.dia + d.tributoDias : tipo == "guilda" ? relogio.dia + d.viagem : 0;
    if (tipo == "faccao") {
        inventario.pagar(d.festa);
        aliancaPorCasamento(alvo, vocacaoDoIrmao(m, tipo) ? d.relacaoVocacao : d.relacao);
        eventos_.push_back({EventoJogo::Tipo::Cartao, jogador.pos, "casamento", m.nome, 0, "Uma aliança de família"});
    }
    const std::string feito = tipo == "aldeia"     ? "foi governar " + dados().mundo.aldeia(alvo)->nome
                              : tipo == "esquadra" ? "assumiu o comando de " + std::ranges::find_if(esquadras, [&](const Esquadra& e) { return std::to_string(e.id) == alvo; })->nome
                              : tipo == "faccao"   ? "se casou e foi viver com " + dados().faccoes.faccao(alvo)->nome
                                                   : std::string("entrou para a guilda");
    eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "bom", "", 0, m.nome + " " + feito + "."});
    marcar(std::format("destino:{}:{}", m.id, tipo), m.nome + " " + feito);
    return true;
}

// O lugar pode deixar de existir (esquadra desfeita, aldeia abandonada): quem estava lá volta para casa
std::vector<std::string> World::conferirDestinos() {
    std::vector<std::string> v;
    for (Membro& m : linhagem.membros) {
        if (m.destino.empty() || !irmao(m.id)) continue;
        const std::string tipo = tipoDe(m.destino), alvo = alvoDe(m.destino);
        bool existe = true;
        if (tipo == "esquadra") existe = std::ranges::any_of(esquadras, [&](const Esquadra& e) { return std::to_string(e.id) == alvo; });
        if (tipo == "aldeia") {
            const auto it = mundoVivo.aldeias.find(alvo);
            existe = it != mundoVivo.aldeias.end() && !it->second.sumiu;
        }
        if (existe) continue;
        m.destino.clear();
        m.proximo = 0;
        v.push_back(std::format("{} voltou para casa e espera um novo destino (Y: a família).", m.nome));
    }
    return v;
}

// Depois da virada do dia: o que cada irmão faz onde está, a mágoa de quem foi esquecido e a disputa sem resposta
void World::noiteDosIrmaos(std::vector<std::string>& notas) {
    const DadosIrmaos& d = dados().linhagem.irmaos;
    for (std::string& n : conferirDestinos()) notas.push_back(std::move(n));
    for (Membro& m : linhagem.membros) {
        if (!irmao(m.id)) continue;
        const bool ela = mulher(m);
        if (m.destino.empty()) {
            const float antes = m.magoa;
            m.magoa = std::min(100.0f, m.magoa + d.magoaNoite);
            if (antes < d.magoaDisputa && m.magoa >= d.magoaDisputa)
                notas.push_back(m.nome + concordar(" se sente {esquecido|esquecida}: sem um destino, vai contestar a próxima coroação (Y: a família).", ela));
            continue;
        }
        m.magoa = std::max(0.0f, m.magoa - d.alivioNoite);
        const std::string tipo = tipoDe(m.destino), alvo = alvoDe(m.destino);
        const bool voc = vocacaoDoIrmao(m, tipo);
        if (tipo == "aldeia") {
            EstadoAldeia& e = mundoVivo.aldeias[alvo];
            e.prosperidade = std::min(100.0f, e.prosperidade + (voc ? d.prosperidadeVocacao : d.prosperidade));
            if (relogio.dia < m.proximo) continue;
            m.proximo = relogio.dia + d.tributoDias;
            const int q = voc ? d.tributoVocacao : d.tributo;
            inventario.adicionar("ouro", q);
            ultimoRelatorio.variacoes.push_back({"ouro|" + m.nome, q});
        } else if (tipo == "guilda" && relogio.dia >= m.proximo) {
            if (m.ferido) {  // sarou: volta para a estrada
                m.ferido = false;
                m.proximo = relogio.dia + d.viagem;
                continue;
            }
            const float sorte = sorteMundo(sementeBase_, relogio.dia, "irmao" + std::to_string(m.id));
            m.proximo = relogio.dia + d.viagem;
            std::vector<std::string> novas;
            for (const ReliquiaDef& r : dados().guilda.reliquias)
                if (!estadoReliquia(r.id)) novas.push_back(r.id);
            if (sorte < d.chanceFerido) {
                m.ferido = true;
                m.proximo = relogio.dia + d.diasFerido;
                notas.push_back(m.nome + concordar(" voltou {ferido|ferida} da estrada e precisa de descanso.", ela));
            } else if (sorte < d.chanceFerido + (voc ? d.chanceReliquiaVocacao : d.chanceReliquia) && !novas.empty()) {
                const std::string id = novas[misturar(sementeBase_, static_cast<uint32_t>(relogio.dia * 131 + m.id)) % novas.size()];
                ganharReliquia(id);
                notas.push_back(std::format("{} voltou da estrada com uma relíquia: {}! (veja na guilda)", m.nome, dados().guilda.reliquia(id)->nome));
            } else {
                inventario.adicionar("ouro", d.saque);
                ultimoRelatorio.variacoes.push_back({"ouro|" + m.nome, d.saque});
                notas.push_back(std::format("{} voltou da estrada com {} de ouro.", m.nome, d.saque));
            }
        }
    }
    if (const Membro* p = pretendente()) {
        estado.felicidade = std::max(0.0f, estado.felicidade - d.adiarFelicidade);
        notas.push_back(std::format("{} ainda contesta a coroa, e o povo se divide (-{:.0f} de felicidade).", p->nome, d.adiarFelicidade));
    }
}

// ---------- a disputa pela coroa ----------

const Membro* World::pretendente() const { return linhagem.disputa ? linhagem.membro(linhagem.disputa) : nullptr; }

const Membro* World::quemVaiContestar() const {
    const Membro* pior = nullptr;
    for (const Membro* m : irmaosDoReinado())
        if (m->magoa >= dados().linhagem.irmaos.magoaDisputa && (!pior || m->magoa > pior->magoa)) pior = m;
    return pior;
}

// O conselho pesa pela lealdade média de quem tem cargo; o povo contente ajuda um pouco
float World::apoioDoConselho() const {
    float soma = 0.0f;
    int n = 0;
    for (const auto& [cargo, npc] : conselho) {
        if (npc.empty()) continue;
        const auto it = lealdade.find(npc);
        soma += it == lealdade.end() ? 50.0f : static_cast<float>(it->second);
        ++n;
    }
    return n == 0 ? 0.0f : soma / n + estado.felicidade * dados().linhagem.irmaos.pesoDoPovo;
}

std::vector<World::OpcaoDisputa> World::opcoesDaDisputa() const {
    const Membro* p = pretendente();
    if (!p) return {};
    const DadosIrmaos& d = dados().linhagem.irmaos;
    const bool ela = mulher(*p);
    const std::string custo = textoCusto(dados(), d.terras);
    const float apoio = apoioDoConselho();
    const bool vence = apoio >= p->magoa;
    return {{"terras", "Dar terras e um título", "Custa " + custo + concordar(". {Ele|Ela} aceita e a família fica em paz.", ela), inventario.tem(d.terras) ? "" : "Faltam recursos."},
            {"conselho", "Levar ao conselho",
             apoio <= 0.0f ? std::string("Conselheiros leais e um povo contente decidiriam a seu favor.")
                           : std::format("Apoio {:.0f} contra mágoa {:.0f}: ", apoio, p->magoa) +
                                 (vence ? std::string("o conselho fica do seu lado, e a fama de justiça cresce.")
                                        : std::format("o conselho se divide. Custa {:.0f} de felicidade e parte do cofre.", d.derrotaFelicidade)),
             apoio > 0.0f ? "" : "Não há conselho."},
            {"exilio", concordar("{Mandá-lo|Mandá-la} embora", ela),
             std::format("Sem custo na hora, mas o povo não esquece: -{:.0f} de felicidade, -{:.0f} de generosidade.", d.exilioFelicidade, d.exilioGenerosidade), ""}};
}

bool World::resolverDisputa(const std::string& opcao) {
    const auto opcoes = opcoesDaDisputa();
    const auto it = std::ranges::find(opcoes, opcao, &OpcaoDisputa::id);
    if (it == opcoes.end()) return false;
    if (!it->falta.empty()) {
        eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, "", "", 0, it->falta});
        return false;
    }
    const DadosIrmaos& d = dados().linhagem.irmaos;
    Membro& p = *linhagem.membro(linhagem.disputa);
    const bool ela = mulher(p);
    std::string fim;
    bool bom = true;
    if (opcao == "terras") {
        inventario.pagar(d.terras);
        fim = concordar(" recebeu terras e um título, e dobrou o joelho diante {do novo herdeiro|da nova herdeira}", herdeira());
    } else if (opcao == "conselho" && apoioDoConselho() >= p.magoa) {
        reputacao.justica = std::min(100.0f, reputacao.justica + d.justica);
        verificarFama();
        fim = " ouviu a decisão do conselho e a aceitou";
    } else if (opcao == "conselho") {
        const int q = std::min(d.derrotaOuroMax, static_cast<int>(inventario.quantidade("ouro") * d.derrotaOuro));
        if (q > 0) inventario.remover("ouro", q);
        estado.felicidade = std::max(0.0f, estado.felicidade - d.derrotaFelicidade);
        fim = q > 0 ? std::format(" dividiu o conselho e partiu com {} de ouro do cofre", q) : std::string(" dividiu o conselho e partiu com metade dos amigos da corte");
        p.destino = "exilio";
        bom = false;
    } else {
        estado.felicidade = std::max(0.0f, estado.felicidade - d.exilioFelicidade);
        reputacao.generosidade = std::max(-100.0f, reputacao.generosidade - d.exilioGenerosidade);
        verificarFama();
        fim = concordar(" foi {mandado|mandada} embora de Valdren", ela);
        p.destino = "exilio";
        bom = false;
    }
    p.magoa = 0.0f;
    linhagem.disputa = 0;
    const std::string texto = p.nome + fim;
    eventos_.push_back({EventoJogo::Tipo::Aviso, jogador.pos, bom ? "bom" : "", "", 0, texto + "."});
    marcar(std::format("disputa:{}", linhagem.reinado), texto);
    return true;
}

}
