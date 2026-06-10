#include <QApplication>
#include "MainWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Finite Automata Simulator");
    app.setOrganizationName("DiplomaProject");

    MainWindow w;
    w.show();

    return app.exec();
}
