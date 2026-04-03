#include "MainWindow.hpp"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SysMon"));
    QApplication::setOrganizationName(QStringLiteral("SysMon"));

    MainWindow w;
    w.show();
    return app.exec();
}
