#include "MainWindow.h"
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QRegularExpression>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QComboBox>
#include <QTimer>
#include <QFont>
#include <QFontMetrics>
#include <QColor>
#include <QSplitter>
#include <QHeaderView>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QMessageBox>

// ── DSL Syntax Highlighter ────────────────────────────────────────────────────

class DslHighlighter : public QSyntaxHighlighter {
public:
    DslHighlighter(QTextDocument* parent) : QSyntaxHighlighter(parent) {
        QTextCharFormat kw;
        kw.setForeground(QColor("#569CD6"));
        kw.setFontWeight(QFont::Bold);

        QTextCharFormat arrow;
        arrow.setForeground(QColor("#CE9178"));

        QTextCharFormat comment;
        comment.setForeground(QColor("#6A9955"));
        comment.setFontItalic(true);

        QTextCharFormat prob;
        prob.setForeground(QColor("#DCDCAA"));

        rules.append({ QRegularExpression(R"(\b(state|initial|final)\b)"), kw });
        // Стрелка: один или больше дефисов, что-нибудь не-'>', ещё дефисы, '>'
        rules.append({ QRegularExpression(R"(-+[^>\-]*-+>)"), arrow });
        rules.append({ QRegularExpression(R"(\([0-9.]+\))"), prob });
        rules.append({ QRegularExpression(R"(#[^\n]*)"), comment });
    }

protected:
    void highlightBlock(const QString& text) override {
        for (const auto& r : rules) {
            auto it = r.pattern.globalMatch(text);
            while (it.hasNext()) {
                auto m = it.next();
                setFormat(m.capturedStart(), m.capturedLength(), r.format);
            }
        }
    }

private:
    struct Rule { QRegularExpression pattern; QTextCharFormat format; };
    QVector<Rule> rules;
};

// ── Примеры автоматов (новый, упрощённый синтаксис) ───────────────────────────

static const QStringList EXAMPLE_NAMES = {
    "DFA: строки, оканчивающиеся на 'ab'",
    "NFA: содержит 'ab' или 'ba'",
    "NFA: пример с ε-переходом",
    "PFA: вероятностный автомат",
    "DFA: двоичные числа, кратные 3"
};

static const QStringList EXAMPLE_CODES = {
    // DFA: оканчивается на ab
    R"(# DFA: принимает строки, оканчивающиеся на "ab"
initial q0
final q2

q0 -a-> q1
q0 -b-> q0
q1 -a-> q1
q1 -b-> q2
q2 -a-> q1
q2 -b-> q0)",

    // NFA: содержит ab или ba
    R"(# NFA: принимает строки, содержащие "ab" или "ba"
initial s0
final s3

s0 -a-> s0
s0 -b-> s0
s0 -a-> s1
s0 -b-> s2
s1 -b-> s3
s2 -a-> s3
s3 -a-> s3
s3 -b-> s3)",

    // ε-NFA
    R"(# ε-NFA: принимает "" или строки, начинающиеся с 'a'
initial p0
final p2

p0 -eps-> p1
p0 -eps-> p2
p1 -a-> p2
p2 -b-> p2)",

    // PFA
    R"(# PFA: вероятностный автомат над {0,1}
initial A
final C

A -0(0.6)-> A
A -0(0.4)-> B
A -1(0.8)-> A
A -1(0.2)-> C
B -0(0.5)-> B
B -0(0.5)-> C
B -1(1.0)-> A
C -0(1.0)-> C
C -1(1.0)-> C)",

    // DFA: двоичные кратные 3
    R"(# DFA: двоичные строки, кратные 3
# Состояния = остаток по mod 3
initial r0
final r0

r0 -0-> r0
r0 -1-> r1
r1 -0-> r2
r1 -1-> r0
r2 -0-> r1
r2 -1-> r2)"
};

// ── MainWindow ────────────────────────────────────────────────────────────────

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Симулятор конечных автоматов");
    // КРУПНЫЙ интерфейс: увеличиваем минимальный размер окна
    setMinimumSize(1600, 950);
    resize(1700, 1000);

    buildUI();
    applyStyleSheet();

    m_runTimer = new QTimer(this);
    m_runTimer->setInterval(600);
    connect(m_runTimer, &QTimer::timeout, this, &MainWindow::onStepClicked);

    m_editor->setPlainText(EXAMPLE_CODES[0]);
    onCodeChanged();
}

MainWindow::~MainWindow() {}

void MainWindow::buildUI() {
    // ── Меню ──────────────────────────────────────────────────────────────────
    auto* fileMenu = menuBar()->addMenu("&Файл");
    auto* exitAct  = fileMenu->addAction("&Выход");
    connect(exitAct, &QAction::triggered, this, &QWidget::close);

    auto* exMenu = menuBar()->addMenu("&Примеры");
    for (int i = 0; i < EXAMPLE_NAMES.size(); ++i) {
        auto* act = exMenu->addAction(EXAMPLE_NAMES[i]);
        connect(act, &QAction::triggered, this, [this, i]{ onLoadExample(i); });
    }

    auto* helpMenu = menuBar()->addMenu("&Справка");
    auto* syntaxAct = helpMenu->addAction("Синтаксис DSL");
    connect(syntaxAct, &QAction::triggered, this, [this]{
        QMessageBox::information(this, "Синтаксис DSL",
            "state <имя>                  объявить состояние\n"
            "initial <имя>                начальное состояние\n"
            "final <имя>[, <имя>]*        финальное(ые) состояние(я)\n\n"
            "Переходы (любая из форм):\n"
            "  A -a-> B                   короткая форма\n"
            "  A --a--> B                 длинная форма\n"
            "  A -a,b-> B                 NFA: несколько символов\n"
            "  A -a(0.7)-> B              PFA: с вероятностью\n"
            "  A -eps-> B                 ε-переход\n\n"
            "# строка комментария\n\n"
            "Тип определяется автоматически:\n"
            "  если есть вероятности      → PFA\n"
            "  ε-переходы или недетерминизм → NFA\n"
            "  иначе                      → DFA"
        );
    });

    // ── Левая панель: редактор ────────────────────────────────────────────────
    auto* leftWidget = new QWidget;
    auto* leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(8, 8, 8, 8);
    leftLayout->setSpacing(8);

    auto* edLabel = new QLabel("  Редактор DSL");
    edLabel->setObjectName("panelHeader");
    leftLayout->addWidget(edLabel);

    m_editor = new QPlainTextEdit;
    m_editor->setObjectName("codeEditor");
    QFont monoFont("JetBrains Mono", 14);
    monoFont.setStyleHint(QFont::Monospace);
    if (!monoFont.exactMatch()) monoFont = QFont("Courier New", 14);
    m_editor->setFont(monoFont);
    m_editor->setTabStopDistance(QFontMetrics(monoFont).horizontalAdvance(' ') * 4);
    new DslHighlighter(m_editor->document());
    leftLayout->addWidget(m_editor, 3);

    // Метка типа
    m_typeLabel = new QLabel("Тип: —");
    m_typeLabel->setObjectName("typeLabel");
    leftLayout->addWidget(m_typeLabel);

    // Поле ввода
    auto* inputRow = new QHBoxLayout;
    auto* inputLabel = new QLabel("Вход:");
    inputLabel->setObjectName("ioLabel");
    inputRow->addWidget(inputLabel);
    m_inputEdit = new QLineEdit;
    m_inputEdit->setPlaceholderText("Введите входную строку…");
    m_inputEdit->setObjectName("inputEdit");
    inputRow->addWidget(m_inputEdit, 1);
    leftLayout->addLayout(inputRow);

    // Кнопки
    auto* btnRow = new QHBoxLayout;
    btnRow->setSpacing(8);
    m_stepBtn  = new QPushButton("▶ Шаг");
    m_runBtn   = new QPushButton("⏩ Запуск");
    m_resetBtn = new QPushButton("↺ Сброс");
    m_stepBtn->setObjectName("stepBtn");
    m_runBtn->setObjectName("runBtn");
    m_resetBtn->setObjectName("resetBtn");
    btnRow->addWidget(m_stepBtn);
    btnRow->addWidget(m_runBtn);
    btnRow->addWidget(m_resetBtn);
    leftLayout->addLayout(btnRow);

    // Лог
    auto* logLabel = new QLabel("  Журнал симуляции");
    logLabel->setObjectName("panelHeader");
    leftLayout->addWidget(logLabel);
    m_logView = new QTextEdit;
    m_logView->setReadOnly(true);
    m_logView->setObjectName("logView");
    m_logView->setMinimumHeight(180);
    m_logView->setMaximumHeight(220);
    leftLayout->addWidget(m_logView, 1);

    // Таблица вероятностей (скрыта по умолчанию)
    m_probTable = new QTableWidget(0, 2);
    m_probTable->setHorizontalHeaderLabels({"Состояние", "Вероятность"});
    m_probTable->horizontalHeader()->setStretchLastSection(true);
    m_probTable->setObjectName("probTable");
    m_probTable->setMinimumHeight(180);
    m_probTable->setMaximumHeight(220);
    m_probTable->hide();
    leftLayout->addWidget(m_probTable);

    // ── Правая панель: граф ───────────────────────────────────────────────────
    auto* rightWidget = new QWidget;
    auto* rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(8, 8, 8, 8);
    rightLayout->setSpacing(8);

    auto* graphLabel = new QLabel("  Граф автомата");
    graphLabel->setObjectName("panelHeader");
    rightLayout->addWidget(graphLabel);

    m_scene    = new QGraphicsScene(this);
    m_renderer = new GraphRenderer(m_scene, this);
    m_graphView = new QGraphicsView(m_scene);
    m_graphView->setRenderHint(QPainter::Antialiasing);
    m_graphView->setRenderHint(QPainter::SmoothPixmapTransform);
    m_graphView->setDragMode(QGraphicsView::ScrollHandDrag);
    m_graphView->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    m_graphView->setObjectName("graphView");
    rightLayout->addWidget(m_graphView);

    // ── Сплиттер ──────────────────────────────────────────────────────────────
    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(leftWidget);
    splitter->addWidget(rightWidget);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    splitter->setSizes({620, 1000});
    splitter->setHandleWidth(4);
    setCentralWidget(splitter);

    // Строка статуса
    m_statusLabel = new QLabel("Готово");
    statusBar()->addWidget(m_statusLabel);

    // ── Сигналы ───────────────────────────────────────────────────────────────
    connect(m_editor,    &QPlainTextEdit::textChanged, this, &MainWindow::onCodeChanged);
    connect(m_stepBtn,   &QPushButton::clicked, this, &MainWindow::onStepClicked);
    connect(m_runBtn,    &QPushButton::clicked, this, &MainWindow::onRunClicked);
    connect(m_resetBtn,  &QPushButton::clicked, this, &MainWindow::onResetClicked);
    connect(m_inputEdit, &QLineEdit::textChanged, this, &MainWindow::onInputChanged);

    m_graphView->setInteractive(true);
    m_graphView->installEventFilter(this);
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event) {
    if (obj == m_graphView && event->type() == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(event);
        double factor = we->angleDelta().y() > 0 ? 1.15 : 0.87;
        m_graphView->scale(factor, factor);
        return true;
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::applyStyleSheet() {
    setStyleSheet(R"(
        QMainWindow, QWidget {
            background: #1e1e2e;
            color: #cdd6f4;
            font-family: "Segoe UI", "DejaVu Sans", sans-serif;
            font-size: 12pt;
        }
        QMenuBar {
            background: #181825;
            color: #cdd6f4;
            border-bottom: 1px solid #313244;
            font-size: 12pt;
            padding: 4px;
        }
        QMenuBar::item { padding: 6px 14px; }
        QMenuBar::item:selected, QMenu::item:selected {
            background: #313244;
        }
        QMenu {
            background: #1e1e2e;
            border: 1px solid #313244;
            font-size: 12pt;
        }
        QMenu::item { padding: 8px 24px; }

        #panelHeader {
            font-size: 14pt;
            font-weight: bold;
            color: #89b4fa;
            padding: 8px 4px;
            border-bottom: 1px solid #313244;
            background: #181825;
        }
        #codeEditor {
            background: #11111b;
            color: #cdd6f4;
            border: 1px solid #313244;
            border-radius: 6px;
            font-size: 14pt;
            padding: 6px;
        }
        #graphView {
            background: #11111b;
            border: 1px solid #313244;
            border-radius: 6px;
        }
        #typeLabel {
            font-weight: bold;
            color: #a6e3a1;
            padding: 8px 12px;
            background: #181825;
            border-radius: 4px;
            font-size: 12pt;
        }
        #ioLabel {
            font-size: 13pt;
            font-weight: bold;
            color: #cdd6f4;
        }
        #inputEdit {
            background: #181825;
            color: #f5c2e7;
            border: 2px solid #585b70;
            border-radius: 6px;
            padding: 8px 12px;
            font-size: 14pt;
            font-family: monospace;
            min-height: 24px;
        }
        #inputEdit:focus { border: 2px solid #89b4fa; }
        QPushButton {
            font-size: 13pt;
            min-height: 36px;
        }
        #stepBtn {
            background: #89b4fa;
            color: #1e1e2e;
            font-weight: bold;
            border: none;
            border-radius: 6px;
            padding: 10px 22px;
        }
        #stepBtn:hover { background: #74c7ec; }
        #stepBtn:disabled { background: #45475a; color: #6c7086; }
        #runBtn {
            background: #a6e3a1;
            color: #1e1e2e;
            font-weight: bold;
            border: none;
            border-radius: 6px;
            padding: 10px 22px;
        }
        #runBtn:hover { background: #94e2d5; }
        #runBtn:disabled { background: #45475a; color: #6c7086; }
        #resetBtn {
            background: #f38ba8;
            color: #1e1e2e;
            font-weight: bold;
            border: none;
            border-radius: 6px;
            padding: 10px 22px;
        }
        #resetBtn:hover { background: #fab387; }
        #logView {
            background: #11111b;
            color: #a6e3a1;
            border: 1px solid #313244;
            border-radius: 6px;
            font-family: monospace;
            font-size: 12pt;
            padding: 6px;
        }
        #probTable {
            background: #11111b;
            color: #cdd6f4;
            gridline-color: #313244;
            border: 1px solid #313244;
            font-size: 12pt;
        }
        #probTable::item { padding: 6px; }
        QHeaderView::section {
            background: #181825;
            color: #89b4fa;
            border: none;
            padding: 8px;
            font-size: 12pt;
            font-weight: bold;
        }
        QScrollBar:vertical, QScrollBar:horizontal {
            background: #1e1e2e;
            width: 12px; height: 12px;
        }
        QScrollBar::handle { background: #45475a; border-radius: 6px; min-height: 30px; }
        QSplitter::handle { background: #313244; width: 4px; }
        QStatusBar {
            background: #181825;
            color: #cdd6f4;
            font-size: 11pt;
            padding: 4px;
        }
        QLabel { color: #cdd6f4; }
    )");
}

// ── Слоты ─────────────────────────────────────────────────────────────────────

void MainWindow::onCodeChanged() {
    m_runTimer->stop();
    m_simRunning = false;
    m_runBtn->setText("⏩ Запуск");

    auto result = m_parser.parse(m_editor->toPlainText());
    if (!result.ok) {
        displayParseError(result);
        m_parseOk = false;
        m_stepBtn->setEnabled(false);
        m_runBtn->setEnabled(false);
        m_renderer->clearHighlight();
        return;
    }

    m_automaton = result.automaton;
    m_parseOk   = true;
    displayParseOk();
    updateTypeLabel();
    m_renderer->renderAutomaton(m_automaton);
    m_graphView->fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);

    m_simulator.init(&m_automaton, m_inputEdit->text());
    m_stepBtn->setEnabled(true);
    m_runBtn->setEnabled(true);

    if (m_automaton.type == AutomatonType::PFA) {
        m_probTable->show();
        updateProbTable();
    } else {
        m_probTable->hide();
    }
}

void MainWindow::onStepClicked() {
    if (!m_parseOk) return;

    if (!m_simulator.canStep()) {
        SimStep cur = m_simulator.currentStep();
        m_renderer->updateHighlight(cur, m_automaton);
        QString msg = cur.accepted ? "<span style='color:#a6e3a1'>✓ ПРИНЯТО</span>"
                                   : "<span style='color:#f38ba8'>✗ ОТКЛОНЕНО</span>";
        m_logView->append(msg);
        m_runTimer->stop();
        m_simRunning = false;
        m_runBtn->setText("⏩ Запуск");
        updateProbTable();
        return;
    }

    SimStep step = m_simulator.step();
    m_renderer->updateHighlight(step, m_automaton);

    QString color = step.accepted ? "#a6e3a1" : step.rejected ? "#f38ba8" : "#cdd6f4";
    m_logView->append(QString("<span style='color:%1'>%2</span>")
                          .arg(color).arg(step.message));

    updateProbTable();

    if (!m_simulator.canStep()) {
        QString msg = step.accepted ? "<span style='color:#a6e3a1'>✓ ПРИНЯТО</span>"
                                    : "<span style='color:#f38ba8'>✗ ОТКЛОНЕНО</span>";
        m_logView->append(msg);
        m_runTimer->stop();
        m_simRunning = false;
        m_runBtn->setText("⏩ Запуск");
    }
}

void MainWindow::onRunClicked() {
    if (!m_parseOk) return;

    if (m_simRunning) {
        m_runTimer->stop();
        m_simRunning = false;
        m_runBtn->setText("⏩ Запуск");
    } else {
        m_simRunning = true;
        m_runBtn->setText("⏸ Пауза");
        m_runTimer->start();
    }
}

void MainWindow::onResetClicked() {
    m_runTimer->stop();
    m_simRunning = false;
    m_runBtn->setText("⏩ Запуск");
    m_logView->clear();

    if (m_parseOk) {
        m_simulator.init(&m_automaton, m_inputEdit->text());
        m_renderer->renderAutomaton(m_automaton);
        m_graphView->fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
        updateProbTable();
    }
}

void MainWindow::onInputChanged(const QString&) {
    if (m_parseOk) {
        m_simulator.init(&m_automaton, m_inputEdit->text());
        m_logView->clear();
        m_renderer->clearHighlight();
        if (m_parseOk) m_renderer->renderAutomaton(m_automaton);
        updateProbTable();
    }
}

void MainWindow::onLoadExample(int idx) {
    if (idx < 0 || idx >= EXAMPLE_CODES.size()) return;
    m_editor->setPlainText(EXAMPLE_CODES[idx]);
    m_inputEdit->clear();
    m_logView->clear();
    onCodeChanged();
}

// ── Помощники ─────────────────────────────────────────────────────────────────

void MainWindow::updateTypeLabel() {
    QString typeName;
    switch (m_automaton.type) {
        case AutomatonType::DFA:  typeName = "DFA (детерминированный)"; break;
        case AutomatonType::NFA:  typeName = "NFA (недетерминированный)"; break;
        case AutomatonType::PFA:  typeName = "PFA (вероятностный)"; break;
        default:                  typeName = "Неизвестно"; break;
    }
    m_typeLabel->setText(QString("Тип: %1   |   Состояний: %2   |   Переходов: %3")
        .arg(typeName)
        .arg(m_automaton.states.size())
        .arg(m_automaton.transitions.size()));
}

void MainWindow::updateProbTable() {
    if (m_automaton.type != AutomatonType::PFA) return;
    const auto& pv = m_simulator.currentStep().probVector;
    m_probTable->setRowCount(m_automaton.states.size());
    int row = 0;
    for (const auto& s : m_automaton.states) {
        double p = pv.value(s.name, 0.0);
        m_probTable->setItem(row, 0, new QTableWidgetItem(s.name));
        m_probTable->setItem(row, 1, new QTableWidgetItem(
            QString("%1").arg(p, 0, 'f', 6)));
        ++row;
    }
}

void MainWindow::displayParseError(const ParseResult& r) {
    m_typeLabel->setText("Тип: — (ошибка разбора)");
    m_typeLabel->setStyleSheet(
        "color: #f38ba8; font-weight: bold; padding: 8px 12px; "
        "background: #181825; border-radius: 4px; font-size: 12pt;");
    m_statusLabel->setText("Ошибка разбора: " + r.error);
    m_logView->setHtml(QString("<span style='color:#f38ba8'>⚠ %1</span>").arg(r.error));
}

void MainWindow::displayParseOk() {
    m_typeLabel->setStyleSheet(
        "color: #a6e3a1; font-weight: bold; padding: 8px 12px; "
        "background: #181825; border-radius: 4px; font-size: 12pt;");
    m_statusLabel->setText("Разбор прошёл успешно.");
}
