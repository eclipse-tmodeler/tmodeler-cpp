/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "intelligence/agent/TAgent.h"
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include "core/Json.h"
#include "core/Log.h"
#include "db/Tdb.h"
#include "extension/intelligence/TAiEngine.h"
#include "modeler/TModeler.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

namespace {

const char* const ABSENT = "pas disponible dans cette version";
constexpr std::size_t SHOWN = 20;

/** En minuscules, accents français, espagnols, portugais et allemands compris. */
std::string lower(std::string s) {
    for (std::size_t i = 0; i < s.size(); i++) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c >= 'A' && c <= 'Z') s[i] = static_cast<char>(c + 32);
        else if (c == 0xC3 && ++i < s.size()) {
            const auto second = static_cast<unsigned char>(s[i]);
            if (second >= 0x80 && second <= 0x9E && second != 0x97) s[i] = static_cast<char>(second + 32);
        }
    }
    return s;
}

/** Les parties d'un texte, sans les espaces autour ni les vides. */
std::vector<std::string> parts(const std::string& text, char by) {
    std::vector<std::string> all;
    for (std::size_t from = 0; from <= text.size();) {
        const std::size_t to = std::min(text.find(by, from), text.size());
        const std::string one = text.substr(from, to - from);
        const std::size_t first = one.find_first_not_of(" \t\r\n"), last = one.find_last_not_of(" \t\r\n");
        if (first != std::string::npos) all.push_back(one.substr(first, last - first + 1));
        from = to + 1;
    }
    return all;
}

std::string joined(const std::vector<std::string>& all, const std::string& by) {
    std::string r;
    for (const std::string& one : all) r += (r.empty() ? "" : by) + one;
    return r;
}

/** Une ligne est gardée si ce champ a cette valeur ; sans champ, toutes le sont. */
bool kept(const std::string& row, const std::string& field, const std::string& value) {
    if (field.empty()) return true;
    const Json all = Json::parse(row, nullptr, false);
    const auto it = all.is_object() ? all.find(field) : all.end();
    if (it == all.end() || it->is_structured()) return false;
    return lower(it->is_string() ? it->get<std::string>() : it->dump()) == lower(value);
}

} // namespace

// ---------------------------------------------------------------- les commandes

std::optional<std::string> TAgentArgs::operator[](const std::string& name) const {
    const auto it = values.find(name);
    return it == values.end() ? std::nullopt : std::optional<std::string>(it->second);
}

std::optional<std::int64_t> TAgentArgs::number(const std::string& name) const {
    const std::string text = string(name);
    try {
        std::size_t read = 0;
        const std::int64_t v = std::stoll(text, &read);
        if (read == text.size()) return v;
    }
    catch (const std::exception&) {}                        // pas un nombre, ou trop grand
    return std::nullopt;
}

TAgentCommand TAgentCommandBuilder::build() const {
    TAgentCommand made = _made;
    if (!made.run) made.run = [name = made.name](const TAgentArgs&, const TAgentDone& done) { done(TAgentResult::error("commande " + name + " sans action")); };
    return made;
}

void TAgentConfig::command(const std::string& name, const std::string& description, bool writes, const std::function<void(TAgentCommandBuilder&)>& block) {
    TAgentCommandBuilder builder(name, description, writes);
    if (block) block(builder);
    _commands.erase(std::remove_if(_commands.begin(), _commands.end(), [&](const TAgentCommand& c) { return c.name == name; }), _commands.end());
    _commands.push_back(builder.build());
}

void TAgentConfig::readable(const TmsGb& tms) {
    if (std::none_of(_models.begin(), _models.end(), [&](const TmsGb& one) { return one.name() == tms.name(); })) _models.push_back(tms);
}

void TAgentConfig::readable(const std::string& name) {
    if (const TmsGb* tms = TModeler::getInstance().findTms(name)) readable(*tms);
}

std::string name(TAgentStatus status) {
    switch (status) {
        case TAgentStatus::DONE: return "DONE";
        case TAgentStatus::FAILED: return "FAILED";
        case TAgentStatus::REFUSED: return "REFUSED";
        case TAgentStatus::UNKNOWN_COMMAND: break;
    }
    return "UNKNOWN_COMMAND";
}

// ---------------------------------------------------------------- les réglages

TAgent& TAgent::getInstance() {
    static TAgent* one = new TAgent();
    return *one;
}

TAgent& TAgent::config(const std::function<void(TAgentConfig&)>& block) {
    TAgent& me = getInstance();
    const TAgentConfig& now = me.rules(block);
    {
        std::lock_guard<std::mutex> g(me._lock);
        me._catalog.reset();
    }
    std::vector<std::string> names;
    for (const TAgentCommand& c : now._commands) names.push_back(c.name);
    me.log("configuré model=" + now.model.value_or("null") + " commandes=" + joined(names, ", "));
    return me;
}

std::shared_ptr<TAgentDeepBase> TAgent::deep() { return attached<TAgentHost>(TModeler::getInstance().aiEngine().agentDeep, *this); }

void TAgent::log(const std::string& message) { Log::d(rules().logTag + ": " + message); }

// ---------------------------------------------------------------- l'instruction

void TAgent::ask(const std::string& instruction, const std::vector<TAgentTurn>& history, const std::optional<std::string>& persona, Reply reply) {
    TAgent& me = getInstance();
    const auto engine = me.deep();
    if (!engine->available()) {
        me.log(std::string(ABSENT) + " : instruction ignorée");
        return reply({ std::nullopt, {}, ABSENT, std::nullopt });
    }
    std::size_t before = 0;
    {
        std::lock_guard<std::mutex> g(me._lock);
        me._instruction = instruction;
        me._steps = 0;
        before = me._journal.size();
    }
    me.loadCatalog([=, &me] {
        TGate::back([=, &me] {
            engine->ask(instruction, history, persona, [=, &me](const TAgentReply& r) {
                TAgentReply told = r;
                if (told.calls.empty()) told.calls = me.since(before);
                TGate::main([reply, told] { reply(told); });
            });
        }, [=, &me](const std::exception& e) {
            TGate::main([reply, told = TAgentReply{ std::nullopt, me.since(before), e.what(), std::nullopt }] { reply(told); });
        });
    });
}

std::vector<TAgentLog> TAgent::since(std::size_t before) const {
    std::lock_guard<std::mutex> g(_lock);
    return { _journal.begin() + static_cast<std::ptrdiff_t>(std::min(before, _journal.size())), _journal.end() };
}

// ---------------------------------------------------------------- les commandes que l'application n'écrit pas

std::vector<TAgentCommand> TAgent::commands() {
    const TAgentConfig& now = rules();
    std::vector<TAgentCommand> all = now._commands;
    {
        std::lock_guard<std::mutex> g(_lock);
        if (_catalog) all.insert(all.end(), _catalog->begin(), _catalog->end());
    }
    for (const TmsGb& tms : now._models) all.push_back(reading(tms));
    if (now._choose) all.push_back(choosing(now._choose));
    return all;
}

void TAgent::loadCatalog(const std::function<void()>& then) {
    auto source = rules()._operations;
    {
        std::lock_guard<std::mutex> g(_lock);
        if (_catalog) source = nullptr;                     // déjà lu
    }
    if (!source) return then();
    const auto keep = [this](std::vector<TAgentCommand> all) {
        std::lock_guard<std::mutex> g(_lock);
        _catalog = std::move(all);
    };
    try {
        source->catalog([this, source, keep, then](const std::vector<TAgentOperation>& operations) {
            std::vector<TAgentCommand> all;
            for (const TAgentOperation& op : operations) {
                all.push_back({ op.name, op.description, op.params, op.writes, [source, op](const TAgentArgs& args, const TAgentDone& done) { source->run(op, args, done); } });
            }
            keep(std::move(all));
            log("catalogue : " + std::to_string(operations.size()) + " opérations");
            then();
        });
    }
    catch (const std::exception& e) {
        log(std::string("catalogue illisible : ") + e.what());
        keep({});
        then();
    }
}

TAgentCommand TAgent::reading(const TmsGb& tms) {
    std::string name = lower(tms.name());
    for (char& c : name) if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9')) c = '_';
    return { "read_" + name, "Lire les " + tms.name() + " de l'application (données locales)",
        { { "field", "Champ à filtrer (facultatif)", false }, { "value", "Valeur du champ (facultatif)", false } }, false,
        [tms](const TAgentArgs& args, const TAgentDone& done) {
            TGate::data(tms, [tms, field = args.string("field"), value = args.string("value"), done] {
                const auto q = tms.openOwned();
                std::shared_ptr<TBaseModel> item;
                std::vector<std::string> rows;
                const auto keep = [&] {
                    std::string row = item ? item->data() : "";
                    if (item && kept(row, field, value)) rows.push_back(std::move(row));
                };
                const bool read = tms.read(*q, [&](TBaseModel** part) {
                    keep();
                    item = std::static_pointer_cast<TBaseModel>(tms.modelClass()->create());
                    *part = item.get();
                });
                if (!read) throw std::runtime_error("lecture impossible");
                keep();
                const std::size_t all = rows.size();
                rows.resize(std::min(all, SHOWN));
                const std::string text = "[" + joined(rows, ",") + "]" + (all > SHOWN ? " (" + std::to_string(all) + " lignes, " + std::to_string(SHOWN) + " montrées)" : "");
                TGate::main([done, text] { done(TAgentResult::ok(text)); });
            }, [done](const std::exception& e) {
                TGate::main([done, why = std::string(e.what())] { done(TAgentResult::error(why)); });
            });
        } };
}

TAgentCommand TAgent::choosing(const TAgentConfig::Choose& choose) {
    return { "ask_choice",
        "Poser une question à réponses fermées à l'utilisateur (il clique sa réponse). À utiliser pour tout choix "
        "parmi des valeurs connues (après avoir vérifié lesquelles sont disponibles).",
        { { "question", "La question, courte" }, { "options", "Les réponses possibles, séparées par |" }, { "multiple", "oui si plusieurs réponses sont possibles", false } }, false,
        [choose](const TAgentArgs& args, const TAgentDone& done) {
            TAgentChoice choice{ args.string("question"), parts(args.string("options"), '|'), false };
            if (choice.options.empty()) return done(TAgentResult::error("aucune réponse proposée"));
            const std::string multiple = lower(args.string("multiple"));
            choice.multiple = multiple == "oui" || multiple == "yes" || multiple == "true" || multiple == "1";
            TGate::main([choose, choice, done] {
                choose(choice, [done](const std::vector<std::string>& picked) {
                    done(picked.empty() ? TAgentResult::error("l'utilisateur n'a pas répondu") : TAgentResult::ok("réponse de l'utilisateur : " + joined(picked, ", ")));
                });
            });
        } };
}

// ---------------------------------------------------------------- les garde-fous

void TAgent::call(const TAgentCall& call, const TAgentDone& result) {
    const auto all = commands();
    const auto it = std::find_if(all.begin(), all.end(), [&](const TAgentCommand& c) { return c.name == call.command; });
    if (it == all.end()) {
        record(call, false, TAgentStatus::UNKNOWN_COMMAND, "commande non autorisée");
        return result(TAgentResult::error("commande inconnue : " + call.command));
    }
    const TAgentCommand command = *it;
    const TAgentConfig& now = rules();
    bool tooMany = false;
    {
        std::lock_guard<std::mutex> g(_lock);
        tooMany = ++_steps > now.maxSteps;
    }
    if (tooMany) {
        record(call, command.writes, TAgentStatus::REFUSED, "maxSteps=" + std::to_string(now.maxSteps) + " atteint");
        return result(TAgentResult::error("trop de commandes pour une instruction"));
    }
    if (!command.writes) return execute(command, call, result);
    if (!now._confirm) {
        record(call, true, TAgentStatus::REFUSED, "aucune confirmation configurée");
        return result(TAgentResult::error("commande " + call.command + " refusée : confirmation requise"));
    }
    TGate::main([this, confirm = now._confirm, command, call, result] {
        confirm(call, [this, command, call, result](bool yes) {
            if (yes) return execute(command, call, result);
            record(call, true, TAgentStatus::REFUSED, "refusée par l'utilisateur");
            result(TAgentResult::error("commande " + call.command + " refusée par l'utilisateur"));
        });
    });
}

void TAgent::execute(const TAgentCommand& command, const TAgentCall& call, const TAgentDone& result) {
    try {
        command.run(call.args, [this, writes = command.writes, call, result](const TAgentResult& r) {
            record(call, writes, r.ok() ? TAgentStatus::DONE : TAgentStatus::FAILED, r.text, r.display);
            result(r);
        });
    }
    catch (const std::exception& e) {
        record(call, command.writes, TAgentStatus::FAILED, e.what());
        result(TAgentResult::error(e.what()));
    }
}

void TAgent::record(const TAgentCall& call, bool writes, TAgentStatus status, const std::optional<std::string>& detail, const std::optional<std::string>& display) {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    TAgentLog line{ std::chrono::duration_cast<std::chrono::milliseconds>(now).count(), std::nullopt, call.command, call.args.values, writes, status, detail, display };
    {
        std::lock_guard<std::mutex> g(_lock);
        line.instruction = _instruction;
        _journal.push_back(line);
    }
    std::vector<std::string> args;
    for (const auto& [key, value] : call.args.values) args.push_back(key + "=" + value);
    log(call.command + " {" + joined(args, ", ") + "} -> " + name(status) + (detail ? " (" + *detail + ")" : ""));
    const auto& journal = rules()._journal;
    if (!journal) return;
    try { journal(line); }
    catch (const std::exception& e) { log(std::string("journal en erreur : ") + e.what()); }
}

} // namespace ai::tambo::tmodeler
