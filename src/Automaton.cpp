#include "Automaton.h"
#include <QSet>
#include <cmath>

State* Automaton::findState(const QString& name) {
    for (auto& s : states)
        if (s.name == name) return &s;
    return nullptr;
}

const State* Automaton::findState(const QString& name) const {
    for (const auto& s : states)
        if (s.name == name) return &s;
    return nullptr;
}

QStringList Automaton::stateNames() const {
    QStringList names;
    for (const auto& s : states) names << s.name;
    return names;
}

QStringList Automaton::alphabet() const {
    QSet<QString> syms;
    for (const auto& t : transitions)
        if (t.symbol != "ε" && t.symbol != "eps") syms.insert(t.symbol);
    return QStringList(syms.begin(), syms.end());
}

void Automaton::detectType() {
    bool hasProbability = false;
    bool hasMultipleTransitions = false;
    bool hasEpsilon = false;

    // Check for probabilities
    for (const auto& t : transitions) {
        if (std::abs(t.probability - 1.0) > 1e-9) { hasProbability = true; break; }
    }
    if (hasProbability) { type = AutomatonType::PFA; return; }

    // Check for epsilon transitions
    for (const auto& t : transitions) {
        if (t.symbol == "ε" || t.symbol == "eps") { hasEpsilon = true; break; }
    }

    // Check for nondeterminism: multiple transitions from same state on same symbol
    QMap<QPair<QString,QString>, QStringList> delta;
    for (const auto& t : transitions) {
        auto key = qMakePair(t.from, t.symbol);
        delta[key].append(t.to);
    }
    for (const auto& targets : delta) {
        if (targets.size() > 1) { hasMultipleTransitions = true; break; }
    }

    if (hasEpsilon || hasMultipleTransitions) {
        type = AutomatonType::NFA;
    } else {
        type = AutomatonType::DFA;
    }
}

void Automaton::clear() {
    states.clear();
    transitions.clear();
    type = AutomatonType::UNKNOWN;
}
