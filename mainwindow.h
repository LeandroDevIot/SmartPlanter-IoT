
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

#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QResizeEvent>


namespace Qt3DRender {
class QTextureLoader;
class QResizeEvent;
class QComboBox;
class QGroupBox;
class QLabel;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void atualizarDados(const QString &topico,
                        const QString &mensagem);
    void iniciarNovoCultivo();

private:
    // Widgets sobrepostos à cena 3D
    QWidget *m_container3D = nullptr;
    QGroupBox *m_painelPlantio = nullptr;
    QComboBox *m_seletorPlanta = nullptr;
    QLabel *m_labelDataPlantio = nullptr;
    QLabel *m_labelDiasCultivo = nullptr;
    QLabel *m_labelFaseCultivo = nullptr;
    QLabel *m_labelStatusCultivo = nullptr;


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

    Qt3DRender::QTextureLoader *m_texturaPainelPlantio = nullptr;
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
    void atualizarPainelPlantio();

    QString m_dataPlantio = "Nao iniciado";
    int m_diasCultivo = 0;
    QString m_faseCultivo = "Nao iniciada";
    QString m_statusCultivo = "Aguardando plantio";
    void plantaSelecionada(int indice);

    Qt3DCore::QEntity *m_seletorPlantaEntity = nullptr;
    Qt3DRender::QTextureLoader *m_texturaSeletorPlanta = nullptr;

    int m_plantaSelecionadaId = -1;
    QString m_nomePlantaSelecionada;
};

#endif // MAINWINDOW_H
