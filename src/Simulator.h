#pragma once
#include "Automaton.h"
#include <QStringList>
#include <QMap>
#include <QSet>

struct SimStep {
    int           symbolIndex = -1;   // which character we just consumed (-1 = initial)
    QSet<QString> activeStates;       // current active state(s)
    QMap<QString, double> probVector; // for PFA: probability distribution
    QString       consumedSymbol;
    bool          accepted = false;
    bool          rejected = false;
    QString       message;
};

class Simulator {
public:
    void init(const Automaton* automaton, const QString& input);
    bool canStep() const;
    SimStep step();
    SimStep currentStep() const { return m_current; }
    void reset();

    QString inputString() const { return m_input; }
    int     stepIndex()   const { return m_stepIdx; }

private:
    const Automaton*    m_automaton = nullptr;
    QString             m_input;
    int                 m_stepIdx = 0;
    SimStep             m_current;
    bool                m_done = false;

    // NFA ε-closure
    QSet<QString> epsilonClosure(const QSet<QString>& states) const;
    // DFA/NFA: get next states for symbol
    QSet<QString> move(const QSet<QString>& states, const QString& sym) const;
    // PFA: update probability vector
    QMap<QString,double> movePFA(const QMap<QString,double>& vec, const QString& sym) const;
};
