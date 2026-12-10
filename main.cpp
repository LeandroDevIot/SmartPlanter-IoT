#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    qputenv("QT3D_RENDERER", "opengl");
    qDebug() << "Backend solicitado:"
             << qEnvironmentVariable("QT3D_RENDERER");
    QCoreApplication::setAttribute(Qt::AA_SynthesizeMouseForUnhandledTouchEvents, true);
    QApplication a(argc, argv);
    MainWindow w;
    w.showFullScreen();
    return a.exec();
}