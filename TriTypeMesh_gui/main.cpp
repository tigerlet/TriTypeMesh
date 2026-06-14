#include <QApplication>
#include <QTimer>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("TriTypeMesh GUI");
    app.setApplicationVersion(TRITYPEMESH_VERSION);
    app.setOrganizationName("TriTypeMesh");

    // Set modern style
    app.setStyle("Fusion");

    MainWindow win;
    win.show();

    return app.exec();
}
