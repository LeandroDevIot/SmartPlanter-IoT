
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPoint>
#include <QEvent>
#include <QString>

#include <Qt3DExtras/Qt3DWindow>
#include <Qt3DCore/QEntity>
#include <Qt3DCore/QTransform>

#include <mqttclient.h>

namespace Qt3DRender {
class QTextureLoader;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void atualizarDados(const QString &topico,
                        const QString &mensagem);

private:
    void atualizarCard(Qt3DRender::QTextureLoader *textura,
                       const QString &titulo,
                       const QString &valor,
                       const QString &unidade);

    MqttClient *m_mqttClient = nullptr;

    Qt3DExtras::Qt3DWindow *m_view = nullptr;
    Qt3DCore::QTransform *m_modeloTransform = nullptr;

    // Referências às texturas dos indicadores
    Qt3DRender::QTextureLoader *m_texturaUmidadeAr = nullptr;
    Qt3DRender::QTextureLoader *m_texturaTemperatura = nullptr;
    Qt3DRender::QTextureLoader *m_texturaUmidadeSolo = nullptr;

    int m_contadorImagens = 0;

    QPoint m_ultimaPos;
    bool m_arrastando = false;

    float m_rotX = 15.0f;
    float m_rotY = 0.0f;
};

#endif // MAINWINDOW_H
