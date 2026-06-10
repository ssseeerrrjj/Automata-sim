#pragma once
#include <QString>
#include <QStringList>
#include <QMap>
#include <QSet>
#include <QVector>
#include <QPair>
#include <QPointF>

enum class AutomatonType { DFA, NFA, PFA, UNKNOWN };

struct Transition {
    QString from;
    QString symbol;
    QString to;
    double probability = 1.0; // Used for PFA
};

struct State {
    QString name;
    bool isInitial = false;
    bool isFinal   = false;
    QPointF pos;   // layout position
};

class Automaton {
public:
    QVector<State>      states;
    QVector<Transition> transitions;
    AutomatonType       type = AutomatonType::UNKNOWN;

    // helpers
    State* findState(const QString& name);
    const State* findState(const QString& name) const;
    QStringList stateNames() const;
    QStringList alphabet() const;

    // auto-detect type from loaded data
    void detectType();
    void clear();
};
