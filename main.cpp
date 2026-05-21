#include <QApplication>
#include <QScreen>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication app(argc, argv);
    app.setApplicationName("NanoPower Monitor");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("NanoEnergy Lab");

    MainWindow w;
    QScreen *screen = QApplication::primaryScreen();
    QRect sg = screen->availableGeometry();
    w.move((sg.width()  - w.width())  / 2,
           (sg.height() - w.height()) / 2);
    w.show();
    return app.exec();
}
