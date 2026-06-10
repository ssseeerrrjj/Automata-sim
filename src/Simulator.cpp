#include "Simulator.h"
#include <cmath>

void Simulator::init(const Automaton* automaton, const QString& input) {
    m_automaton = automaton;
    m_input     = input;
    m_stepIdx   = 0;
    m_done      = false;

    // Build initial step
    m_current = SimStep();
    m_current.symbolIndex = -1;
    m_current.consumedSymbol = "";

    if (!m_automaton) return;

    if (m_automaton->type == AutomatonType::PFA) {
        // Initial probability vector: 1.0 for initial states
        for (const auto& s : m_automaton->states)
            if (s.isInitial)
                m_current.probVector[s.name] = 1.0;
        // Normalise (should already sum to 1, but be safe)
        double sum = 0;
        for (auto v : m_current.probVector) sum += v;
        if (sum > 1e-12)
            for (auto& v : m_current.probVector) v /= sum;
    } else {
        // DFA / NFA
        for (const auto& s : m_automaton->states)
            if (s.isInitial) m_current.activeStates.insert(s.name);
        m_current.activeStates = epsilonClosure(m_current.activeStates);
    }

    m_current.message = QString("Initialized. Input: \"%1\"").arg(m_input);
}

bool Simulator::canStep() const {
    return m_automaton && !m_done && m_stepIdx < m_input.size();
}

SimStep Simulator::step() {
    if (!canStep()) return m_current;

    QString sym = QString(m_input[m_stepIdx]);
    m_stepIdx++;

    SimStep next;
    next.symbolIndex    = m_stepIdx - 1;
    next.consumedSymbol = sym;

    if (m_automaton->type == AutomatonType::PFA) {
        next.probVector = movePFA(m_current.probVector, sym);

        // Check acceptance: sum of probabilities in final states
        double acceptProb = 0;
        for (const auto& s : m_automaton->states)
            if (s.isFinal && next.probVector.contains(s.name))
                acceptProb += next.probVector[s.name];

        if (m_stepIdx >= m_input.size()) {
            next.message = QString("Step %1: consumed '%2'. Accept probability: %3")
                           .arg(m_stepIdx).arg(sym).arg(acceptProb, 0, 'f', 4);
            next.accepted = acceptProb > 0.5;
            next.rejected = !next.accepted;
            m_done = true;
        } else {
            next.message = QString("Step %1: consumed '%2'").arg(m_stepIdx).arg(sym);
        }
    } else {
        next.activeStates = epsilonClosure(move(m_current.activeStates, sym));

        if (next.activeStates.isEmpty()) {
            next.message  = QString("Step %1: consumed '%2' → dead state (rejected)").arg(m_stepIdx).arg(sym);
            next.rejected = true;
            m_done        = true;
        } else if (m_stepIdx >= m_input.size()) {
            // Check final
            bool accepted = false;
            for (const auto& sn : next.activeStates) {
                const State* s = m_automaton->findState(sn);
                if (s && s->isFinal) { accepted = true; break; }
            }
            next.accepted = accepted;
            next.rejected = !accepted;
            next.message  = QString("Step %1: consumed '%2' → %3")
                            .arg(m_stepIdx).arg(sym)
                            .arg(accepted ? "ACCEPTED ✓" : "REJECTED ✗");
            m_done = true;
        } else {
            next.message = QString("Step %1: consumed '%2' → {%3}")
                           .arg(m_stepIdx).arg(sym)
                           .arg(QStringList(next.activeStates.begin(), next.activeStates.end()).join(", "));
        }
    }

    m_current = next;
    return m_current;
}

void Simulator::reset() {
    if (m_automaton) init(m_automaton, m_input);
}

QSet<QString> Simulator::epsilonClosure(const QSet<QString>& states) const {
    QSet<QString> closure = states;
    QList<QString> worklist(states.begin(), states.end());

    while (!worklist.isEmpty()) {
        QString cur = worklist.takeFirst();
        for (const auto& t : m_automaton->transitions) {
            if (t.from == cur && (t.symbol == "ε" || t.symbol == "eps")) {
                if (!closure.contains(t.to)) {
                    closure.insert(t.to);
                    worklist.append(t.to);
                }
            }
        }
    }
    return closure;
}

QSet<QString> Simulator::move(const QSet<QString>& states, const QString& sym) const {
    QSet<QString> result;
    for (const auto& sn : states)
        for (const auto& t : m_automaton->transitions)
            if (t.from == sn && t.symbol == sym)
                result.insert(t.to);
    return result;
}

QMap<QString,double> Simulator::movePFA(const QMap<QString,double>& vec, const QString& sym) const {
    QMap<QString,double> next;
    for (auto it = vec.begin(); it != vec.end(); ++it) {
        const QString& from = it.key();
        double prob = it.value();
        if (prob < 1e-12) continue;
        for (const auto& t : m_automaton->transitions) {
            if (t.from == from && t.symbol == sym) {
                next[t.to] += prob * t.probability;
            }
        }
    }
    return next;
}
