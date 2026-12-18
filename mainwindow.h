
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

#include <QTimer>
#include <QQuaternion>


#include <QChart>
#include <QChartView>
#include <QLineSeries>
#include <QDateTimeAxis>
#include <QValueAxis>
#include <QSqlDatabase>
#include "plantarepository.h"


namespace Qt3DRender {
class QTextureLoader;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void atualizarDados(const QString &topico,
                        const QString &mensagem);

private:
    QSqlDatabase m_bancoDados;
    bool conectarBancoDados();
    PlantaRepository *m_plantaRepository = nullptr;
    void atualizarCard(Qt3DRender::QTextureLoader *textura,
                       const QString &titulo,
                       const QString &valor,
                       const QString &unidade);

    QChart *m_graficoBomba = nullptr;
    QLineSeries *m_serieBomba = nullptr;
    QDateTimeAxis *m_eixoTempo = nullptr;
    QDateTimeAxis *m_eixoData = nullptr;
    QValueAxis *m_eixoEstado = nullptr;

    QChartView *m_visualizadorGrafico = nullptr;

    Qt3DRender::QTextureLoader *m_texturaGraficoBomba = nullptr;

    bool m_bombaLigada = false;
    bool m_estadoGraficoInicializado = false;
    qint64 m_ultimoTempoGrafico = 0;


    QTimer *m_timerRotacao;
    float m_rotY = 0.0f;

    MqttClient *m_mqttClient = nullptr;

    Qt3DExtras::Qt3DWindow *m_view = nullptr;
    Qt3DCore::QTransform *m_modeloTransform = nullptr;

    // Referências às texturas dos indicadores
    Qt3DRender::QTextureLoader *m_texturaUmidadeAr = nullptr;
    Qt3DRender::QTextureLoader *m_texturaTemperatura = nullptr;
    Qt3DRender::QTextureLoader *m_texturaUmidadeSolo = nullptr;

    int m_contadorImagens = 0;

    void atualizarGraficoBomba();


};

#endif // MAINWINDOW_H
