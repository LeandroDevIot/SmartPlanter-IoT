#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QEvent>
#include <QKeyEvent>
#include <QString>
#include <QHash>
#include <QList>
#include <QPair>
#include <QImage>
#include <QTemporaryDir>
#include <QTimer>
#include <QSqlDatabase>

#include <Qt3DExtras/Qt3DWindow>
#include <Qt3DCore/QEntity>
#include <Qt3DCore/QTransform>

#include <QChart>
#include <QChartView>
#include <QLineSeries>
#include <QDateTimeAxis>
#include <QValueAxis>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

#include "mqttclient.h"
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
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void atualizarDados(const QString &topico, const QString &mensagem);
    void sincronizarCultivoAtivoComEsp32();
    void iniciarNovoCultivo();

private:
    bool conectarBancoDados();
    void carregarPlantas();

    Qt3DCore::QEntity *criarPlanoTexturizado(
        Qt3DCore::QEntity *parent,
        float largura,
        float altura,
        const QVector3D &posicao,
        Qt3DRender::QTextureLoader **outTextura);

    void atualizarTexturaComImagem(
        Qt3DRender::QTextureLoader *textura,
        const QString &chave,
        const QImage &imagem);

    void atualizarCard(
        Qt3DRender::QTextureLoader *textura,
        const QString &chave,
        const QString &titulo,
        const QString &valor,
        const QString &subtitulo = QString(),
        const QColor &corValor = Qt::white);

    void configurarGraficoBomba();
    void carregarHistoricoBombaSalvo();
    void renderizarGraficoBomba();
    void atualizarGraficoBomba();
    void atualizarPainelPlantio();
    void publicarCultivoAtivo(const Cultivo &cultivo);

    // Infraestrutura e dados
    QWidget *m_container3D = nullptr;
    QSqlDatabase m_bancoDados;
    PlantaRepository *m_plantaRepository = nullptr;
    MqttClient *m_mqttClient = nullptr;

    QList<Planta> m_plantas;
    int m_plantaSelecionadaId = -1;
    QString m_nomePlantaSelecionada;

    // Diretório temporário para texturas (evita acúmulo de arquivos no disco)
    QTemporaryDir m_dirTexturas;
    QHash<QString, bool> m_slotTexturaAlternado;
    QHash<QString, QString> m_ultimosValoresCard;

    // Gráfico da bomba (histórico de transições para degrau contínuo sem distorção)
    QChart *m_graficoBomba = nullptr;
    QLineSeries *m_serieBomba = nullptr;
    QDateTimeAxis *m_eixoTempo = nullptr;
    QValueAxis *m_eixoEstado = nullptr;
    QChartView *m_visualizadorGrafico = nullptr;
    QTimer *m_timerGrafico = nullptr;
    QList<QPair<qint64, int>> m_historicoBomba;

    bool m_bombaLigada = false;
    bool m_estadoGraficoInicializado = false;
    bool m_telaCompacta = false;

    // Cena 3D
    Qt3DExtras::Qt3DWindow *m_view = nullptr;
    Qt3DCore::QTransform *m_modeloTransform = nullptr;
    float m_rotY = 0.0f;

    // Texturas dos painéis e indicadores 3D
    Qt3DRender::QTextureLoader *m_texturaTemperatura = nullptr;
    Qt3DRender::QTextureLoader *m_texturaUmidadeAr = nullptr;
    Qt3DRender::QTextureLoader *m_texturaUmidadeSolo = nullptr;
    Qt3DRender::QTextureLoader *m_texturaCooler = nullptr;
    Qt3DRender::QTextureLoader *m_texturaGraficoBomba = nullptr;
    Qt3DRender::QTextureLoader *m_texturaPainelPlantio = nullptr;
    Qt3DRender::QTextureLoader *m_texturaSeletorPlanta = nullptr;

    Qt3DCore::QEntity *m_seletorPlantaEntity = nullptr;
};

#endif // MAINWINDOW_H
