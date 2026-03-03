#include <QApplication>
#include "MainWindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("FastSSH");
    app.setApplicationVersion("1.0");
    app.setOrganizationName("ZiumOS (neziw)");

    MainWindow window;
    window.show();

    return app.exec();
}