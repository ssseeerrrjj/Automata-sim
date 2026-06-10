#pragma once
#include <QMainWindow>
#include <QSplitter>
#include <QPlainTextEdit>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QStatusBar>
#include <QTextEdit>

#include "Automaton.h"
#include "Parser.h"
#include "Simulator.h"
#include "GraphRenderer.h"

class SyntaxHighlighter;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void onCodeChanged();
    void onStepClicked();
    void onRunClicked();
    void onResetClicked();
    void onInputChanged(const QString& text);
    void onLoadExample(int idx);

private:
    void buildUI();
    void buildExamples();
    void applyStyleSheet();
    void updateTypeLabel();
    void updateProbTable();
    void displayParseError(const ParseResult& r);
    void displayParseOk();

    // Widgets
    QPlainTextEdit* m_editor       = nullptr;
    QGraphicsView*  m_graphView    = nullptr;
    QGraphicsScene* m_scene        = nullptr;
    QLineEdit*      m_inputEdit    = nullptr;
    QPushButton*    m_stepBtn      = nullptr;
    QPushButton*    m_runBtn       = nullptr;
    QPushButton*    m_resetBtn     = nullptr;
    QLabel*         m_typeLabel    = nullptr;
    QLabel*         m_statusLabel  = nullptr;
    QTableWidget*   m_probTable    = nullptr;
    QTextEdit*      m_logView      = nullptr;

    // Logic
    Automaton       m_automaton;
    Parser          m_parser;
    Simulator       m_simulator;
    GraphRenderer*  m_renderer     = nullptr;

    bool            m_parseOk      = false;
    bool            m_simRunning   = false;

    QTimer*         m_runTimer     = nullptr;
};
