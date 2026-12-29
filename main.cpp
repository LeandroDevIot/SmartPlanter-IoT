#include "mainwindow.h"

#include <QApplication>
#include <QSurfaceFormat>
#include <QDebug>

int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
    // No Raspberry Pi 3 (VC4 OpenGL 2.1), usar XCB + backend OpenGL ativa
    // aceleração por hardware (sem precisar de LIBGL_ALWAYS_SOFTWARE=1).
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
    // Desativa o plugin de tema GTK3 para evitar conflito GDK Wayland vs XCB
    // (que gera GLib-GObject-CRITICAL: g_object_unref no Raspberry Pi OS / labwc).
    qputenv("QT_QPA_PLATFORMTHEME", "");
    qputenv("GDK_BACKEND", "x11");
#endif

    if (!qEnvironmentVariableIsSet("QT3D_RENDERER")) {
        qputenv("QT3D_RENDERER", "opengl");
    }

    qDebug() << "Backend solicitado:" << qEnvironmentVariable("QT3D_RENDERER");

#ifdef Q_OS_LINUX
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(0);      // Evita custo de MSAA 4x na GPU VC4 do Raspberry Pi 3
    format.setSwapInterval(1); // VSync para rotação suave sem tearing
    QSurfaceFormat::setDefaultFormat(format);
#endif

    QCoreApplication::setAttribute(Qt::AA_SynthesizeMouseForUnhandledTouchEvents, true);
    QApplication a(argc, argv);

    MainWindow w;
    w.showFullScreen();
    return a.exec();
}