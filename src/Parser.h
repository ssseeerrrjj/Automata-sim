#pragma once
#include "Automaton.h"
#include <QString>
#include <QStringList>

struct ParseResult {
    bool        ok = true;
    QString     error;
    int         errorLine = -1;
    Automaton   automaton;
};

class Parser {
public:
    // DSL Grammar:
    //   state <name>               -- declare state (optional, inferred from transitions)
    //   initial <name>             -- set initial state
    //   final <name> [, <name>]*   -- set final state(s)
    //   <A> --<sym>--> <B>         -- DFA/NFA transition
    //   <A> --<sym>(p)--> <B>      -- PFA transition with probability p
    //   <A> --<s1>,<s2>--> <B>     -- NFA: multiple symbols
    //   # comment
    ParseResult parse(const QString& source);

private:
    void ensureState(Automaton& a, const QString& name);
    bool parseTransitionLine(const QString& line, Automaton& a, QString& err);
};
