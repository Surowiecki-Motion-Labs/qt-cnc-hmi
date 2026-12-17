#include "mainwindow.h"
#include "hmiversion.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("SML CNC HMI"));
    QCoreApplication::setApplicationVersion(QStringLiteral(HMI_VERSION_STRING));

    MainWindow w;
    w.show();
    return QCoreApplication::exec();
}
