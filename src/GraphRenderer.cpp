#include "GraphRenderer.h"
#include <QGraphicsEllipseItem>
#include <QGraphicsTextItem>
#include <QGraphicsLineItem>
#include <QGraphicsPathItem>
#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QQueue>
#include <cmath>
#include <algorithm>

GraphRenderer::GraphRenderer(QGraphicsScene* scene, QObject* parent)
    : QObject(parent), m_scene(scene) {}

// ─────────────────────────────────────────────────────────────────────────────
//  LAYOUT
//
//  Двухэтапный алгоритм:
//   1) Layered layout по BFS от начального состояния — узлы расставляются
//      слева направо по уровням; внутри уровня — равномерно по вертикали.
//   2) Force-directed «релаксация» — поправка позиций, чтобы:
//        — узлы, оказавшиеся слишком близко, разлетались (сильное отталкивание
//          на коротких дистанциях);
//        — связанные узлы притягивались (упругая пружина к идеальной длине);
//        — компоненты, не связанные с начальным, всё равно равномерно
//          размещались.
//
//  Главное отличие от прежней реализации: гарантированный минимальный
//  зазор (HARD-CONSTRAINT) после force-релаксации — проход, который
//  физически раздвигает любые пары узлов, оказавшиеся ближе MIN_DIST.
// ─────────────────────────────────────────────────────────────────────────────

void GraphRenderer::computeLayout(const Automaton& a) {
    m_positions.clear();
    const int n = a.states.size();
    if (n == 0) return;

    // ── ЭТАП 1. Layered layout (BFS от начального состояния) ────────────
    QMap<QString, int> level;          // имя → уровень
    QMap<QString, int> indexInLvl;     // имя → позиция внутри уровня

    QString rootName;
    for (const auto& s : a.states) if (s.isInitial) { rootName = s.name; break; }
    if (rootName.isEmpty()) rootName = a.states[0].name;

    // BFS по графу (рассматриваем переходы как ориентированные рёбра)
    QMap<QString, QVector<QString>> adj;
    for (const auto& t : a.transitions) {
        if (t.from == t.to) continue;
        adj[t.from].append(t.to);
    }

    QQueue<QString> q;
    q.enqueue(rootName);
    level[rootName] = 0;

    while (!q.isEmpty()) {
        QString u = q.dequeue();
        for (const auto& v : adj.value(u)) {
            if (!level.contains(v)) {
                level[v] = level[u] + 1;
                q.enqueue(v);
            }
        }
    }
    // Узлы, не достижимые из начального, кладём на доп. уровни
    int maxLvl = 0;
    for (auto it = level.begin(); it != level.end(); ++it)
        maxLvl = std::max(maxLvl, it.value());
    for (const auto& s : a.states) {
        if (!level.contains(s.name)) {
            ++maxLvl;
            level[s.name] = maxLvl;
        }
    }

    // Сгруппируем по уровням
    QMap<int, QStringList> byLevel;
    for (const auto& s : a.states) byLevel[level[s.name]].append(s.name);

    // Начальные позиции по сетке
    for (auto it = byLevel.begin(); it != byLevel.end(); ++it) {
        int lvl = it.key();
        const QStringList& names = it.value();
        int k = names.size();
        for (int i = 0; i < k; ++i) {
            double x = lvl * LEVEL_DX;
            double y = (i - (k - 1) / 2.0) * LEVEL_DY;
            m_positions[names[i]] = QPointF(x, y);
            indexInLvl[names[i]] = i;
        }
    }

    if (n == 1) return;

    // ── ЭТАП 2. Force-directed уточнение (мягкая релаксация) ────────────
    //
    //   Идеальная длина пружины K соответствует одному «шагу сетки» —
    //   так force-этап только подправляет позиции, не ломая структуру.
    //
    //   REPEL_NEAR — сильное отталкивание на расстояниях, меньших MIN_DIST.
    //   Это и решает проблему наложения.

    const double MIN_DIST = 2 * R + NODE_GAP;   // минимум между центрами
    const double K        = LEVEL_DX * 0.9;     // идеальная длина пружины
    const double REPEL    = MIN_DIST * MIN_DIST * 35.0;

    const int    ITER = 250;
    double       temp = LEVEL_DX * 0.4;
    const double cool = 0.97;

    QMap<QString, QPointF> disp;

    for (int iter = 0; iter < ITER; ++iter) {
        for (const auto& v : a.states) disp[v.name] = {0, 0};

        // Отталкивание (все пары)
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                const QString& ni = a.states[i].name;
                const QString& nj = a.states[j].name;
                QPointF delta = m_positions[ni] - m_positions[nj];
                double dist = std::hypot(delta.x(), delta.y()) + 0.01;
                double force = REPEL / (dist * dist);
                QPointF f = delta / dist * force;
                disp[ni] += f;
                disp[nj] -= f;
            }
        }

        // Притяжение по рёбрам (пружина)
        for (const auto& t : a.transitions) {
            if (t.from == t.to) continue;
            if (!m_positions.contains(t.from) || !m_positions.contains(t.to)) continue;
            QPointF delta = m_positions[t.from] - m_positions[t.to];
            double dist = std::hypot(delta.x(), delta.y()) + 0.01;
            double force = (dist * dist) / K;
            QPointF f = delta / dist * force;
            disp[t.from] -= f;
            disp[t.to]   += f;
        }

        // Применение перемещения с ограничением по температуре
        for (const auto& v : a.states) {
            QPointF d = disp[v.name];
            double dlen = std::hypot(d.x(), d.y()) + 0.01;
            m_positions[v.name] += d / dlen * std::min(dlen, temp);
        }
        temp *= cool;
    }

    // ── ЭТАП 3. ЖЁСТКОЕ разрешение коллизий (post-processing) ──────────
    //
    //   После force-этапа узлы могут всё ещё быть ближе MIN_DIST.
    //   Делаем фиксированное количество итераций «разлёта»: для каждой пары
    //   ближе MIN_DIST разводим её ровно настолько, чтобы зазор соблюлся.

    const int RESOLVE_ITER = 50;
    for (int it = 0; it < RESOLVE_ITER; ++it) {
        bool moved = false;
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                const QString& ni = a.states[i].name;
                const QString& nj = a.states[j].name;
                QPointF delta = m_positions[ni] - m_positions[nj];
                double dist = std::hypot(delta.x(), delta.y());
                if (dist < MIN_DIST) {
                    if (dist < 0.01) {
                        // Узлы практически совпали — толкаем по случайному направлению
                        delta = QPointF((i % 2 ? 1 : -1) * 1.0, (j % 2 ? 1 : -1) * 1.0);
                        dist = std::hypot(delta.x(), delta.y());
                    }
                    double overlap = (MIN_DIST - dist) / 2.0;
                    QPointF push = delta / dist * overlap;
                    m_positions[ni] += push;
                    m_positions[nj] -= push;
                    moved = true;
                }
            }
        }
        if (!moved) break;
    }
}

// ── Стрелка ───────────────────────────────────────────────────────────────────

static QPointF pointOnCircle(QPointF center, QPointF target, double r) {
    QPointF d = target - center;
    double len = std::hypot(d.x(), d.y()) + 1e-9;
    return center + d / len * r;
}

void GraphRenderer::drawArrow(QGraphicsScene* scene, QPointF from, QPointF to,
                              const QString& label, QColor color, bool isSelf) {
    QPen pen(color, isSelf ? 2.2 : 2.4);
    pen.setCapStyle(Qt::RoundCap);

    if (isSelf) {
        // Петля над состоянием
        double lx = from.x(), ly = from.y();
        QPainterPath path;
        path.moveTo(lx - R * 0.5, ly - R);
        path.cubicTo(lx - R * 1.8, ly - R * 2.8,
                     lx + R * 1.8, ly - R * 2.8,
                     lx + R * 0.5, ly - R);
        auto* item = scene->addPath(path, pen);
        item->setZValue(1);

        // Наконечник
        QPointF tip(lx + R * 0.5, ly - R);
        QPolygonF arrow;
        arrow << tip << QPointF(tip.x() - 10, tip.y() - 6)
                     << QPointF(tip.x() - 5, tip.y() + 6);
        scene->addPolygon(arrow, pen, QBrush(color))->setZValue(1);

        // Метка
        auto* txt = scene->addText(label);
        txt->setDefaultTextColor(color);
        txt->setFont(QFont("Monospace", 12, QFont::Bold));
        txt->setPos(lx - txt->boundingRect().width() / 2, ly - R * 3.2);
        txt->setZValue(2);
        return;
    }

    QPointF src = pointOnCircle(from, to, R);
    QPointF dst = pointOnCircle(to, from, R);

    // Перпендикулярный сдвиг — изгиб дуги
    QPointF d = to - from;
    double len = std::hypot(d.x(), d.y()) + 1e-9;
    QPointF perp(-d.y() / len, d.x() / len);
    double curve = 28.0;

    QPointF ctrl = (src + dst) / 2 + perp * curve;

    QPainterPath path;
    path.moveTo(src);
    path.quadTo(ctrl, dst);
    scene->addPath(path, pen)->setZValue(1);

    // Наконечник
    QPointF dir = dst - ctrl;
    double dlen = std::hypot(dir.x(), dir.y()) + 1e-9;
    dir /= dlen;
    QPointF perp2(-dir.y(), dir.x());
    QPolygonF arrow;
    arrow << dst
          << dst - dir * 14 + perp2 * 6
          << dst - dir * 14 - perp2 * 6;
    scene->addPolygon(arrow, pen, QBrush(color))->setZValue(1);

    // Метка в середине дуги
    QPointF mid = path.pointAtPercent(0.5);
    auto* txt = scene->addText(label);
    txt->setDefaultTextColor(color);
    txt->setFont(QFont("Monospace", 12, QFont::Bold));
    // Подложка для читаемости (чтобы метка не сливалась с дугой)
    QRectF br = txt->boundingRect();
    auto* bg = scene->addRect(
        QRectF(mid.x() - br.width() / 2 - 3, mid.y() - br.height() / 2 - 1,
               br.width() + 6, br.height() + 2),
        QPen(Qt::NoPen),
        QBrush(QColor(0x11, 0x11, 0x1b, 200)));
    bg->setZValue(1.5);
    txt->setPos(mid.x() - br.width() / 2,
                mid.y() - br.height() / 2);
    txt->setZValue(2);
}

// ── Состояние ─────────────────────────────────────────────────────────────────

void GraphRenderer::drawState(const State& s, bool highlighted, double prob) {
    if (!m_positions.contains(s.name)) return;
    QPointF c = m_positions[s.name];

    QColor fillColor;
    QColor borderColor;

    if (highlighted) {
        fillColor   = QColor(0xff, 0xd7, 0x00);
        borderColor = QColor(0xff, 0x88, 0x00);
    } else if (s.isFinal) {
        fillColor   = QColor(0xc8, 0xff, 0xc8);
        borderColor = QColor(0x00, 0x88, 0x00);
    } else if (s.isInitial) {
        fillColor   = QColor(0xc8, 0xe8, 0xff);
        borderColor = QColor(0x00, 0x55, 0xaa);
    } else {
        fillColor   = QColor(0xf0, 0xf0, 0xf8);
        borderColor = QColor(0x44, 0x44, 0x88);
    }

    QPen pen(borderColor, highlighted ? 3.5 : 2.5);
    QBrush brush(fillColor);

    // Внешний круг
    m_scene->addEllipse(c.x() - R, c.y() - R, 2 * R, 2 * R, pen, brush)->setZValue(3);

    // Двойной круг — финальное состояние
    if (s.isFinal) {
        QPen innerPen(borderColor, 1.8);
        m_scene->addEllipse(c.x() - R + 6, c.y() - R + 6,
                            2 * (R - 6), 2 * (R - 6),
                            innerPen, Qt::NoBrush)->setZValue(3);
    }

    // Имя состояния (крупно)
    auto* txt = m_scene->addText(s.name);
    txt->setDefaultTextColor(QColor(0x11, 0x11, 0x33));
    QFont f("Monospace", 14, QFont::Bold);
    txt->setFont(f);
    txt->setPos(c.x() - txt->boundingRect().width() / 2,
                c.y() - txt->boundingRect().height() / 2);
    txt->setZValue(4);

    // Вероятность (для PFA) — крупный шрифт под кружком
    if (prob >= 0.0) {
        auto* ptxt = m_scene->addText(QString("%1%").arg(prob * 100, 0, 'f', 1));
        ptxt->setDefaultTextColor(QColor(0xcc, 0x44, 0x00));
        ptxt->setFont(QFont("Monospace", 11, QFont::Bold));
        ptxt->setPos(c.x() - ptxt->boundingRect().width() / 2, c.y() + R + 4);
        ptxt->setZValue(4);
    }

    // Стрелочка к начальному состоянию
    if (s.isInitial) {
        QPointF start(c.x() - R - 40, c.y());
        QPointF end  (c.x() - R,      c.y());
        m_scene->addLine(start.x(), start.y(), end.x(), end.y(),
                         QPen(QColor(0x00, 0x55, 0xaa), 2.5))->setZValue(2);
        QPolygonF arr;
        arr << end
            << QPointF(end.x() - 12, end.y() - 6)
            << QPointF(end.x() - 12, end.y() + 6);
        m_scene->addPolygon(arr, QPen(QColor(0x00, 0x55, 0xaa)),
                            QBrush(QColor(0x00, 0x55, 0xaa)))->setZValue(2);
    }
}

// ── Public API ────────────────────────────────────────────────────────────────

void GraphRenderer::renderAutomaton(const Automaton& automaton) {
    m_scene->clear();
    m_lastAutomaton = &automaton;
    if (automaton.states.isEmpty()) return;

    computeLayout(automaton);

    // Группируем переходы по (from, to), чтобы объединить метки
    QMap<QPair<QString, QString>, QStringList> edgeLabels;
    for (const auto& t : automaton.transitions) {
        auto key = qMakePair(t.from, t.to);
        QString lbl = t.symbol;
        if (automaton.type == AutomatonType::PFA)
            lbl += QString("(%1)").arg(t.probability, 0, 'f', 2);
        edgeLabels[key].append(lbl);
    }

    // Рисуем рёбра
    for (auto it = edgeLabels.begin(); it != edgeLabels.end(); ++it) {
        auto key = it.key();
        QString lbl = it.value().join(", ");
        bool isSelf = (key.first == key.second);

        if (!m_positions.contains(key.first) || !m_positions.contains(key.second)) continue;
        drawArrow(m_scene, m_positions[key.first], m_positions[key.second],
                  lbl, QColor(0x9a, 0x9a, 0xc8), isSelf);
    }

    // Рисуем состояния
    for (const auto& s : automaton.states)
        drawState(s, false);

    m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-40, -40, 40, 40));
}

void GraphRenderer::updateHighlight(const SimStep& step, const Automaton& automaton) {
    m_scene->clear();
    m_lastAutomaton = &automaton;
    if (automaton.states.isEmpty()) return;

    QMap<QPair<QString, QString>, QStringList> edgeLabels;
    for (const auto& t : automaton.transitions) {
        auto key = qMakePair(t.from, t.to);
        QString lbl = t.symbol;
        if (automaton.type == AutomatonType::PFA)
            lbl += QString("(%1)").arg(t.probability, 0, 'f', 2);
        edgeLabels[key].append(lbl);
    }

    for (auto it = edgeLabels.begin(); it != edgeLabels.end(); ++it) {
        auto key = it.key();
        QString lbl = it.value().join(", ");
        bool isSelf = (key.first == key.second);
        bool active = step.activeStates.contains(key.first) ||
                      (!step.probVector.isEmpty() && step.probVector.value(key.first, 0) > 1e-9);

        if (!m_positions.contains(key.first) || !m_positions.contains(key.second)) continue;
        QColor edgeColor = active ? QColor(0xff, 0x88, 0x00) : QColor(0x9a, 0x9a, 0xc8);
        drawArrow(m_scene, m_positions[key.first], m_positions[key.second],
                  lbl, edgeColor, isSelf);
    }

    for (const auto& s : automaton.states) {
        bool   hl   = false;
        double prob = -1.0;
        if (automaton.type == AutomatonType::PFA) {
            prob = step.probVector.value(s.name, 0.0);
            hl   = prob > 1e-9;
        } else {
            hl = step.activeStates.contains(s.name);
        }
        drawState(s, hl, (automaton.type == AutomatonType::PFA) ? prob : -1.0);
    }

    m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-40, -40, 40, 40));
}

void GraphRenderer::clearHighlight() {
    if (m_lastAutomaton) renderAutomaton(*m_lastAutomaton);
}
