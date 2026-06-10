#pragma once
#include "Automaton.h"
#include "Simulator.h"
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QMap>
#include <QPointF>

class GraphRenderer : public QObject {
    Q_OBJECT
public:
    explicit GraphRenderer(QGraphicsScene* scene, QObject* parent = nullptr);

    void renderAutomaton(const Automaton& automaton);
    void updateHighlight(const SimStep& step, const Automaton& automaton);
    void clearHighlight();

private:
    QGraphicsScene* m_scene;

    // Layout
    void computeLayout(const Automaton& a);
    QMap<QString, QPointF> m_positions;

    // Drawing helpers
    void drawState(const State& s, bool highlighted, double prob = -1.0);

    // Arrow drawing
    void drawArrow(QGraphicsScene* scene, QPointF from, QPointF to,
                   const QString& label, QColor color, bool isSelf);

    // ── Размеры (увеличены для крупного интерфейса) ──
    static constexpr double R       = 45.0;   // радиус кружка состояния
    // Идеальная дистанция между центрами узлов: 2R + запас
    static constexpr double NODE_GAP = 80.0;   // минимальный зазор между ободами
    static constexpr double LEVEL_DX = 200.0;  // шаг по горизонтали между уровнями
    static constexpr double LEVEL_DY = 150.0;  // шаг по вертикали внутри уровня

    const Automaton* m_lastAutomaton = nullptr;
};
