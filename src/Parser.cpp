#include "Parser.h"
#include <QRegularExpression>
#include <QDebug>

void Parser::ensureState(Automaton& a, const QString& name) {
    if (!a.findState(name)) {
        State s; s.name = name;
        a.states.append(s);
    }
}

bool Parser::parseTransitionLine(const QString& line, Automaton& a, QString& err) {
    // Принимаем оба синтаксиса:
    //   FROM --label--> TO         (длинная форма)
    //   FROM -label-> TO           (короткая форма)
    //   FROM -label(prob)-> TO     (с вероятностью)
    //   FROM ---label---> TO       (любое число дефисов >= 1)
    //
    // Группы регулярки:
    //   1: FROM       — имя состояния (без пробелов)
    //   2: label      — метка (без '>' и '(')
    //   3: prob       — необязательная вероятность в скобках
    //   4: TO         — имя состояния (без пробелов)
    static QRegularExpression re(
        R"(^\s*(\S+)\s*-+\s*([^>(\-]+?)\s*(?:\(\s*([0-9.]+)\s*\))?\s*-+>\s*(\S+)\s*$)"
    );
    auto m = re.match(line);
    if (!m.hasMatch()) {
        err = QString("Не могу разобрать переход: '%1'").arg(line);
        return false;
    }

    QString from   = m.captured(1).trimmed();
    QString label  = m.captured(2).trimmed();
    QString probStr= m.captured(3).trimmed();
    QString to     = m.captured(4).trimmed();

    if (label.isEmpty()) {
        err = QString("Пустая метка перехода в строке: '%1'").arg(line);
        return false;
    }

    ensureState(a, from);
    ensureState(a, to);

    // Метка может содержать запятые → несколько символов (NFA-сокращение)
    QStringList symbols = label.split(',', Qt::SkipEmptyParts);

    double prob = 1.0;
    if (!probStr.isEmpty()) prob = probStr.toDouble();

    for (const auto& sym : symbols) {
        Transition t;
        t.from        = from;
        t.symbol      = sym.trimmed();
        t.to          = to;
        t.probability = prob;
        a.transitions.append(t);
    }
    return true;
}

ParseResult Parser::parse(const QString& source) {
    ParseResult result;
    Automaton&  a = result.automaton;

    QStringList lines = source.split('\n');
    int lineNo = 0;

    static QRegularExpression reState(
        R"(^\s*state\s+(\S+)\s*$)", QRegularExpression::CaseInsensitiveOption);
    static QRegularExpression reInitial(
        R"(^\s*initial\s+(\S+)\s*$)", QRegularExpression::CaseInsensitiveOption);
    static QRegularExpression reFinal(
        R"(^\s*final\s+(.+)$)", QRegularExpression::CaseInsensitiveOption);
    static QRegularExpression reEmpty(R"(^\s*$)");

    // Регулярка для определения, что строка — это переход.
    // Должна быть последовательность дефисов, затем '>'.
    static QRegularExpression reIsTransition(R"(-+>)");

    for (const QString& rawLine : lines) {
        ++lineNo;
        QString line = rawLine;

        // Убираем строчные комментарии (#...)
        int cIdx = line.indexOf('#');
        if (cIdx >= 0) line = line.left(cIdx);
        line = line.trimmed();

        if (reEmpty.match(line).hasMatch()) continue;

        if (reState.match(line).hasMatch()) {
            auto m = reState.match(line);
            ensureState(a, m.captured(1));
        } else if (reInitial.match(line).hasMatch()) {
            auto m = reInitial.match(line);
            QString name = m.captured(1);
            ensureState(a, name);
            for (auto& s : a.states) s.isInitial = false;
            a.findState(name)->isInitial = true;
        } else if (reFinal.match(line).hasMatch()) {
            auto m = reFinal.match(line);
            QStringList names = m.captured(1).split(',', Qt::SkipEmptyParts);
            for (const auto& n : names) {
                QString name = n.trimmed();
                ensureState(a, name);
                a.findState(name)->isFinal = true;
            }
        } else if (reIsTransition.match(line).hasMatch()) {
            QString err;
            if (!parseTransitionLine(line, a, err)) {
                result.ok = false;
                result.error = QString("Строка %1: %2").arg(lineNo).arg(err);
                result.errorLine = lineNo;
                return result;
            }
        } else {
            result.ok = false;
            result.error = QString("Строка %1: неизвестный синтаксис: '%2'")
                              .arg(lineNo).arg(line);
            result.errorLine = lineNo;
            return result;
        }
    }

    // Валидация: должно быть хотя бы одно начальное состояние
    bool hasInitial = false;
    for (const auto& s : a.states) if (s.isInitial) { hasInitial = true; break; }
    if (!a.states.isEmpty() && !hasInitial) {
        result.ok = false;
        result.error = "Не задано начальное состояние. Используйте: initial <имя>";
        return result;
    }

    a.detectType();
    return result;
}
