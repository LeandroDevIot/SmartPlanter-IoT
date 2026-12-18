
#include "mainwindow.h"

#include <QWidget>
#include <QMouseEvent>
#include <QCoreApplication>
#include <QFile>
#include <QDebug>
#include <QUrl>
#include <QColor>
#include <QVector3D>
#include <QImage>
#include <QPainter>
#include <QFont>


#include <Qt3DRender/QCamera>
#include <Qt3DRender/QCameraLens>
#include <Qt3DRender/QMesh>
#include <Qt3DRender/QRenderSettings>
#include <Qt3DRender/QDirectionalLight>
#include <Qt3DRender/QTexture>

#include <Qt3DExtras/QForwardRenderer>
#include <Qt3DExtras/QPhongMaterial>
#include <Qt3DExtras/QPlaneMesh>
#include <Qt3DExtras/QTextureMaterial>


#include <QQuaternion>
#include <QTimer>

#include <QChart>
#include <QChartView>
#include <QLineSeries>
#include <QDateTimeAxis>
#include <QValueAxis>
#include <QDateTime>
#include <QElapsedTimer>
#include <QPen>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QComboBox>
#include <QPushButton>
#include <QGroupBox>



MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{


    // 1. Configuração MQTT
    m_mqttClient = new MqttClient(this);

    if(!conectarBancoDados()){
        qWarning() << "Aplicação iniciou sem conexão com o banco.";
    }

    if(m_bancoDados.isOpen()){
        m_plantaRepository = new PlantaRepository(m_bancoDados);
    }

    if(m_plantaRepository != nullptr){
        bool sucesso = false;

        QList<Planta> plantas =
            m_plantaRepository->listarTodas(sucesso);

        if (!sucesso) {
            qDebug() << "Não foi possível carregar as plantas.";
        } else {
            qDebug() << "Quantidade de plantas encontradas:"
                     << plantas.size();

            for (const Planta &planta : plantas) {
                qDebug() << "Planta:"
                         << planta.id
                         << planta.nome
                         << planta.nomeCientifico;
            }
        }
    }

    connect(m_mqttClient,
            &MqttClient::mensagemRecebida,
            this,
            &MainWindow::atualizarDados);


    // 2. Cria a janela 3D
    m_view = new Qt3DExtras::Qt3DWindow();

    m_view->defaultFrameGraph()->setClearColor(
        QColor(0x1E, 0x1E, 0x1E)
        );

    m_view->renderSettings()->setRenderPolicy(
        Qt3DRender::QRenderSettings::OnDemand
        );


    // 3. Incorpora a janela 3D no QMainWindow
    QWidget *container =
        QWidget::createWindowContainer(m_view, this);

    setCentralWidget(container);


    //===============================================
    // Graficos chart
    //===============================================


    m_graficoBomba = new QChart();

    m_graficoBomba->setTitle("IRRIGAÇÃO");
    m_graficoBomba->legend()->hide();

    m_graficoBomba->setBackgroundBrush(QColor(15, 35, 28));

    m_graficoBomba->setTitleBrush(Qt::white);

    // Título do gráfico
    m_graficoBomba->setTitleFont(QFont("Arial", 24, QFont::Bold));

    m_serieBomba = new QLineSeries();

    m_serieBomba->setColor(QColor(80, 220, 140));

    m_graficoBomba->addSeries(m_serieBomba);

    //estado da bomba
    m_eixoEstado = new QValueAxis();

    m_eixoEstado->setRange(0,1);
    m_eixoEstado->setTickCount(2);
    m_eixoEstado->setLabelFormat("%d");
    m_eixoEstado->setLabelsColor(Qt::white);


    m_graficoBomba->addAxis(m_eixoEstado, Qt::AlignLeft);

    m_serieBomba->attachAxis(m_eixoEstado);

    // eixo horizontal linha do tempo
    m_eixoTempo = new QDateTimeAxis();
    m_eixoData = new QDateTimeAxis();

    m_eixoTempo->setFormat("HH:mm:ss");
    m_eixoData->setFormat("dd/MM/yy");
    m_eixoTempo->setLabelsColor(Qt::white);

    m_eixoTempo->setLabelsFont(
        QFont("Arial", 22, QFont::Bold)
        );

    m_eixoData->setLabelsFont(
        QFont("Arial", 22, QFont::Bold)
        );

    QDateTime agora = QDateTime::currentDateTime();

    m_eixoTempo->setRange(
        agora.addSecs(-300),
        agora
        );

    m_graficoBomba->addAxis(m_eixoTempo, Qt::AlignBottom);

    m_serieBomba->attachAxis(m_eixoTempo);


    m_graficoBomba->addAxis(m_eixoData, Qt::AlignBottom);

    m_serieBomba->attachAxis(m_eixoData);

    m_visualizadorGrafico = new QChartView(m_graficoBomba);

    m_visualizadorGrafico->setRenderHint(QPainter::Antialiasing);

    m_visualizadorGrafico->setFixedSize(800,350);

    m_visualizadorGrafico->setStyleSheet("background-color: rgb(15, 35, 28);");


    // 4. Configuração da câmera
    Qt3DRender::QCamera *camera = m_view->camera();

    camera->lens()->setPerspectiveProjection(
        45.0f,
        16.0f / 9.0f,
        0.1f,
        100.0f
        );

    camera->setPosition(
        QVector3D(0.0f, 2.2f, 7.5f)
        );

    camera->setViewCenter(
        QVector3D(0.0f, 0.4f, 0.0f)
        );


    // 5. Entidade raiz da cena
    auto *rootEntity = new Qt3DCore::QEntity();


    QImage imagemGrafico(800, 350, QImage::Format_RGBA8888);

    imagemGrafico.fill(QColor(15, 35, 28));

    QPainter painterGrafico(&imagemGrafico);

    m_visualizadorGrafico->render(&painterGrafico);

    painterGrafico.end();

    QString caminhoGrafico = QCoreApplication::applicationDirPath() +"/grafico_bomba.png";


    imagemGrafico.save(caminhoGrafico);




    //================================================================================
    // painel 3d de irrigação
    //================================================================================

    auto *graficoEntity = new Qt3DCore::QEntity(rootEntity);
    auto *graficoMesh = new Qt3DExtras::QPlaneMesh();
    graficoMesh->setWidth(2.4f);
    graficoMesh->setHeight(1.05f);
    m_texturaGraficoBomba = new Qt3DRender::QTextureLoader(graficoEntity);
    m_texturaGraficoBomba->setSource(QUrl::fromLocalFile(caminhoGrafico));
    m_texturaGraficoBomba->setMirrored(false);
    auto *graficoMaterial = new Qt3DExtras::QTextureMaterial();
    graficoMaterial->setTexture(m_texturaGraficoBomba);
    auto *graficoTransform = new Qt3DCore::QTransform();
    graficoTransform->setTranslation(QVector3D(-2.0f, 1.5f, 0.0f));
    graficoTransform->setRotationX(76.5f);

    graficoEntity->addComponent(graficoMesh);
    graficoEntity->addComponent(graficoMaterial);
    graficoEntity->addComponent(graficoTransform);




    // =====================================================
    // 6. IMAGEM DO INDICADOR DE UMIDADE DO AR
    // =====================================================

    QImage imagemIndicador(
        512,
        200,
        QImage::Format_RGBA8888
        );

    imagemIndicador.fill(
        QColor(15, 35, 28, 255)
        );

    QPainter painter(&imagemIndicador);

    painter.setRenderHint(QPainter::Antialiasing);

    painter.setBrush(
        QColor(15, 35, 28, 255)
        );

    painter.setPen(
        QColor(255, 255, 255, 100)
        );

    painter.drawRoundedRect(
        5, 5, 502, 190, 25, 25
        );

    painter.setPen(Qt::white);

    painter.setFont(
        QFont("Arial", 22, QFont::Bold)
        );

    painter.drawText(
        25, 65, "UMIDADE DO AR"
        );

    painter.setFont(
        QFont("Arial", 48, QFont::Bold)
        );

    painter.drawText(
        25, 140, "68%"
        );

    painter.end();


    // Salva a imagem
    QString caminhoIndicador =
        QCoreApplication::applicationDirPath()
        + "/indicador.png";

    imagemIndicador.save(caminhoIndicador);


    // =====================================================
    // 7. IMAGEM DO INDICADOR DE TEMPERATURA DO AR
    // =====================================================

    QImage imagemTemperatura(
        512,
        200,
        QImage::Format_RGBA8888
        );

    imagemTemperatura.fill(
        QColor(15, 35, 28, 255)
        );

    QPainter painterTemperatura(&imagemTemperatura);

    painterTemperatura.setRenderHint(
        QPainter::Antialiasing
        );

    painterTemperatura.setBrush(
        QColor(15, 35, 28, 255)
        );

    painterTemperatura.setPen(
        QColor(255, 255, 255, 100)
        );

    painterTemperatura.drawRoundedRect(
        5, 5, 502, 190, 25, 25
        );

    painterTemperatura.setPen(Qt::white);

    painterTemperatura.setFont(
        QFont("Arial", 22, QFont::Bold)
        );

    painterTemperatura.drawText(
        25, 65, "TEMPERATURA DO AR"
        );

    painterTemperatura.setFont(
        QFont("Arial", 48, QFont::Bold)
        );

    painterTemperatura.drawText(
        25, 140, "27.5 C"
        );

    painterTemperatura.end();


    QString caminhoTemperatura =
        QCoreApplication::applicationDirPath()
        + "/temperatura.png";

    imagemTemperatura.save(caminhoTemperatura);


    // =====================================================
    // 8. IMAGEM DO INDICADOR DE UMIDADE DO SOLO
    // =====================================================

    QImage imagemSolo(
        512,
        200,
        QImage::Format_RGBA8888
        );

    imagemSolo.fill(
        QColor(15, 35, 28, 255)
        );

    QPainter painterSolo(&imagemSolo);

    painterSolo.setRenderHint(
        QPainter::Antialiasing
        );

    painterSolo.setBrush(
        QColor(15, 35, 28, 255)
        );

    painterSolo.setPen(
        QColor(255, 255, 255, 100)
        );

    painterSolo.drawRoundedRect(
        5, 5, 502, 190, 25, 25
        );

    painterSolo.setPen(Qt::white);

    painterSolo.setFont(
        QFont("Arial", 22, QFont::Bold)
        );

    painterSolo.drawText(
        25, 65, "UMIDADE DO SOLO"
        );

    painterSolo.setFont(
        QFont("Arial", 48, QFont::Bold)
        );

    painterSolo.drawText(
        25, 140, "65%"
        );

    painterSolo.end();


    QString caminhoSolo =
        QCoreApplication::applicationDirPath()
        + "/solo.png";

    imagemSolo.save(caminhoSolo);


    // =====================================================
    // 9. CARTÃO 3D - UMIDADE DO AR
    // =====================================================

    auto *cartaoEntity =
        new Qt3DCore::QEntity(rootEntity);

    auto *cartaoMesh =
        new Qt3DExtras::QPlaneMesh();

    cartaoMesh->setWidth(1.8f);
    cartaoMesh->setHeight(0.7f);

    auto *texturaIndicador =
        new Qt3DRender::QTextureLoader(cartaoEntity);

    m_texturaUmidadeAr = texturaIndicador;

    texturaIndicador->setSource(
        QUrl::fromLocalFile(caminhoIndicador)
        );

    texturaIndicador->setMirrored(false);

    auto *cartaoMaterial =
        new Qt3DExtras::QTextureMaterial();

    cartaoMaterial->setTexture(texturaIndicador);

    auto *cartaoTransform =
        new Qt3DCore::QTransform();

    cartaoTransform->setTranslation(
        QVector3D(2.3f, 0.5f, 0.0f)
        );

    cartaoTransform->setRotationX(76.5f);

    cartaoEntity->addComponent(cartaoMesh);
    cartaoEntity->addComponent(cartaoMaterial);
    cartaoEntity->addComponent(cartaoTransform);


    // =====================================================
    // 10. CARTÃO 3D - TEMPERATURA DO AR
    // =====================================================

    auto *temperaturaEntity =
        new Qt3DCore::QEntity(rootEntity);

    auto *temperaturaMesh =
        new Qt3DExtras::QPlaneMesh();

    temperaturaMesh->setWidth(1.8f);
    temperaturaMesh->setHeight(0.7f);

    auto *temperaturaTextura =
        new Qt3DRender::QTextureLoader(temperaturaEntity);

    m_texturaTemperatura = temperaturaTextura;

    temperaturaTextura->setSource(
        QUrl::fromLocalFile(caminhoTemperatura)
        );

    temperaturaTextura->setMirrored(false);

    auto *temperaturaMaterial =
        new Qt3DExtras::QTextureMaterial();

    temperaturaMaterial->setTexture(temperaturaTextura);

    auto *temperaturaTransform =
        new Qt3DCore::QTransform();

    temperaturaTransform->setTranslation(
        QVector3D(2.3f, 1.5f, 0.0f)
        );

    temperaturaTransform->setRotationX(76.5f);

    temperaturaEntity->addComponent(temperaturaMesh);
    temperaturaEntity->addComponent(temperaturaMaterial);
    temperaturaEntity->addComponent(temperaturaTransform);


    // =====================================================
    // 11. CARTÃO 3D - UMIDADE DO SOLO
    // =====================================================

    auto *soloEntity =
        new Qt3DCore::QEntity(rootEntity);

    auto *soloMesh =
        new Qt3DExtras::QPlaneMesh();

    soloMesh->setWidth(1.8f);
    soloMesh->setHeight(0.7f);

    auto *soloTextura =
        new Qt3DRender::QTextureLoader(soloEntity);

    m_texturaUmidadeSolo = soloTextura;

    soloTextura->setSource(
        QUrl::fromLocalFile(caminhoSolo)
        );

    soloTextura->setMirrored(false);

    auto *soloMaterial =
        new Qt3DExtras::QTextureMaterial();

    soloMaterial->setTexture(soloTextura);

    auto *soloTransform =
        new Qt3DCore::QTransform();

    soloTransform->setTranslation(
        QVector3D(2.3f, -0.5f, 0.0f)
        );

    soloTransform->setRotationX(76.5f);

    soloEntity->addComponent(soloMesh);
    soloEntity->addComponent(soloMaterial);
    soloEntity->addComponent(soloTransform);


    // =====================================================
    // 12. FUNDO DO CENÁRIO
    // =====================================================

    auto *fundoEntity =
        new Qt3DCore::QEntity(rootEntity);

    auto *fundoMesh =
        new Qt3DExtras::QPlaneMesh();

    fundoMesh->setWidth(22.0f);
    fundoMesh->setHeight(14.4f);

    auto *fundoTextura =
        new Qt3DRender::QTextureLoader(fundoEntity);

    fundoTextura->setSource(
        QUrl("qrc:/fundo_cultivo.png")
        );

    fundoTextura->setMirrored(false);

    connect(
        fundoTextura,
        &Qt3DRender::QAbstractTexture::statusChanged,
        this,
        [](Qt3DRender::QAbstractTexture::Status status) {
            qDebug() << "Status da textura:" << status;
        }
        );

    auto *fundoMaterial =
        new Qt3DExtras::QTextureMaterial();

    fundoMaterial->setTexture(fundoTextura);

    auto *fundoTransform =
        new Qt3DCore::QTransform();

    fundoTransform->setTranslation(
        QVector3D(0.0f, 1.6f, -5.0f)
        );

    fundoTransform->setRotationX(76.5f);
    fundoTransform->setRotationY(0.0f);
    fundoTransform->setRotationZ(0.0f);

    fundoEntity->addComponent(fundoMesh);
    fundoEntity->addComponent(fundoMaterial);
    fundoEntity->addComponent(fundoTransform);


    // =====================================================
    // 13. ILUMINAÇÃO
    // =====================================================

    auto *lightEntity =
        new Qt3DCore::QEntity(rootEntity);

    auto *light =
        new Qt3DRender::QDirectionalLight(lightEntity);

    light->setColor(Qt::white);
    light->setIntensity(0.9f);

    light->setWorldDirection(
        QVector3D(-0.5f, -1.0f, -0.8f)
        );

    lightEntity->addComponent(light);


    // =====================================================
    // 14. GRUPO DO VASO E DA AREIA
    // =====================================================

    auto *conjuntoEntity =
        new Qt3DCore::QEntity(rootEntity);

    m_modeloTransform =
        new Qt3DCore::QTransform();

    m_modeloTransform->setScale(0.55f);

    m_modeloTransform->setRotation(
        QQuaternion::fromEulerAngles(12.0f, 0.0f, 0.0f)
        );

    conjuntoEntity->addComponent(m_modeloTransform);

    // Rotação automática do vaso
    m_timerRotacao = new QTimer(this);

    connect(m_timerRotacao, &QTimer::timeout, this, [this]() {

        m_rotY += 0.15f;

        if (m_rotY >= 360.0f) {
            m_rotY -= 360.0f;
        }

        m_modeloTransform->setRotation(
            QQuaternion::fromEulerAngles(12.0f, m_rotY, 0.0f)
            );

    });

    m_timerRotacao->start(30);


    const QString appDir =
        QCoreApplication::applicationDirPath();


    // =====================================================
    // 15. FUNÇÃO PARA CARREGAR MODELOS 3D
    // =====================================================

    auto carregarMalha =
        [this, &appDir](const QString &nomeArquivo)
        -> Qt3DRender::QMesh * {

        auto *mesh = new Qt3DRender::QMesh();

        connect(
            mesh,
            &Qt3DRender::QMesh::statusChanged,
            this,
            [this, nomeArquivo](Qt3DRender::QMesh::Status status) {

                if (status == Qt3DRender::QMesh::Ready) {

                    m_modeloTransform->setScale(0.5501f);
                    m_modeloTransform->setScale(0.55f);

                } else if (status == Qt3DRender::QMesh::Error) {

                    qWarning()
                    << "Falha ao carregar malha 3D:"
                    << nomeArquivo;
                }
            }
            );

        if (QFile::exists(":/"+ nomeArquivo)) {

            mesh->setSource(
                QUrl("qrc:/" + nomeArquivo)
                );

        } else if (QFile::exists(appDir + "/" + nomeArquivo)) {

            mesh->setSource(
                QUrl::fromLocalFile(
                    appDir + "/" + nomeArquivo
                    )
                );

        } else {

            qWarning()
            << "Arquivo 3D nao encontrado:"
            << appDir + "/" + nomeArquivo;
        }

        return mesh;
    };


    // =====================================================
    // 16. VASO
    // =====================================================

    auto *vasoEntity =
        new Qt3DCore::QEntity(conjuntoEntity);

    Qt3DRender::QMesh *vasoMesh =
        carregarMalha("vaso.obj");

    auto *vasoMaterial =
        new Qt3DExtras::QPhongMaterial();

    vasoMaterial->setDiffuse(
        QColor(0xC8, 0x6D, 0x51)
        );

    vasoMaterial->setAmbient(
        QColor(0x4A, 0x28, 0x1E)
        );

    vasoMaterial->setShininess(0.0f);

    vasoEntity->addComponent(vasoMesh);
    vasoEntity->addComponent(vasoMaterial);


    // =====================================================
    // 17. AREIA
    // =====================================================

    auto *areiaEntity =
        new Qt3DCore::QEntity(conjuntoEntity);

    Qt3DRender::QMesh *areiaMesh =
        carregarMalha("areia.obj");

    auto *areiaMaterial =
        new Qt3DExtras::QPhongMaterial();

    areiaMaterial->setDiffuse(
        QColor(0xD9, 0xB3, 0x82)
        );

    areiaMaterial->setAmbient(
        QColor(0x52, 0x43, 0x30)
        );

    areiaMaterial->setShininess(0.0f);

    areiaEntity->addComponent(areiaMesh);
    areiaEntity->addComponent(areiaMaterial);


    // =====================================================
    // 18. FINALIZA A CENA
    // =====================================================

    m_view->setRootEntity(rootEntity);

}


MainWindow::~MainWindow()
{
    delete m_plantaRepository;
}


//==============================================================
// conexao com banco sql lite
//===============================================================

bool MainWindow::conectarBancoDados()
{
    m_bancoDados = QSqlDatabase::addDatabase(
        "QSQLITE", "conexao_smartplanter");

    m_bancoDados.setDatabaseName(
        "C:/Users/leand/smartplanter.db");

    if (!m_bancoDados.open()) {
        qDebug() << "Erro ao conectar ao SQLite:"
                 << m_bancoDados.lastError().text();

        return false;
    }

    qDebug() << "Banco SQLite conectado com sucesso!";

    return true;
}

// =========================================================
// EVENTOS DO MOUSE - ROTAÇÃO DO VASO
// =========================================================

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::atualizarDados(
    const QString &topico,
    const QString &mensagem)
{
    if (topico == "smartplanter/umidade_ar") {

        atualizarCard(
            m_texturaUmidadeAr,
            "UMIDADE DO AR",
            mensagem,
            "%"
            );

    } else if (topico == "smartplanter/temperatura_ar") {

        atualizarCard(
            m_texturaTemperatura,
            "TEMPERATURA DO AR",
            mensagem,
            "C"
            );

    } else if (topico == "smartplanter/umidade_solo") {

        atualizarCard(
            m_texturaUmidadeSolo,
            "UMIDADE DO SOLO",
            mensagem,
            "%"
            );
    } else if (topico == "smartplanter/estado_bomba") {

        if (mensagem == "LIGADA") {
            m_bombaLigada = true;

        } else if (mensagem == "DESLIGADA") {
            m_bombaLigada = false;

        } else {
            return;
        }

        atualizarGraficoBomba();

        qDebug() << "Estado da bomba:"
                 << (m_bombaLigada ? "LIGADA" : "DESLIGADA");
    }
}

//====================================================================================================================================
//grafico bom
//====================================================================================================================================

void MainWindow::atualizarGraficoBomba()
{
    qint64 agora = QDateTime::currentMSecsSinceEpoch();

    qreal estadoAtual = m_bombaLigada ? 1.0 : 0.0;

    if (!m_estadoGraficoInicializado) {

        m_serieBomba->append(agora, estadoAtual);

        m_estadoGraficoInicializado = true;

    } else {

        qreal estadoAnterior = m_serieBomba->at(
                                                   m_serieBomba->count() - 1
                                                   ).y();

        m_serieBomba->append(m_ultimoTempoGrafico, estadoAnterior);

        m_serieBomba->append(agora, estadoAtual);
    }

        m_ultimoTempoGrafico = agora;

    qDebug() << "Quantidade de pontos:"
             << m_serieBomba->count();

    qDebug() << "Estado atual:"
             << estadoAtual;

        QDateTime fim = QDateTime::fromMSecsSinceEpoch(agora);

        m_eixoTempo->setRange(
            fim.addSecs(-300),
            fim
            );
        // Gera uma nova imagem do gráfico
        QImage imagemGrafico(
            800,
            350,
            QImage::Format_RGBA8888
            );

        imagemGrafico.fill(QColor(15, 35, 28));

        m_visualizadorGrafico->resize(800, 350);
        m_visualizadorGrafico->ensurePolished();

        QPainter painterGrafico(&imagemGrafico);

        m_graficoBomba->resize(800, 350);

        m_visualizadorGrafico->scene()->render(
            &painterGrafico,
            QRectF(0, 0, 800, 350),
            m_visualizadorGrafico->scene()->sceneRect()
            );

        painterGrafico.end();

        // Salva com nome exclusivo para evitar cache
        QString caminhoGrafico =
            QCoreApplication::applicationDirPath()
            + QString("/grafico_bomba_%1.png")
                  .arg(++m_contadorImagens);

        if (!imagemGrafico.save(caminhoGrafico)) {
            qWarning() << "Erro ao salvar imagem do gráfico";
            return;
        }

        qDebug() << "Imagem do gráfico salva em:" << caminhoGrafico;
        qDebug() << "Dimensões:" << imagemGrafico.size();
        qDebug() << "Tamanho do widget:" << m_visualizadorGrafico->size();

        // Atualiza a textura no cenário 3D
        m_texturaGraficoBomba->setSource(
            QUrl::fromLocalFile(caminhoGrafico)
            );
}



void MainWindow::atualizarCard(
    Qt3DRender::QTextureLoader *textura,
    const QString &titulo,
    const QString &valor,
    const QString &unidade)
{
    if (textura == nullptr) {
        qWarning() << "Textura não encontrada:" << titulo;
        return;
    }

    // Cria uma nova imagem para o indicador
    QImage imagem(512, 200, QImage::Format_RGBA8888);

    imagem.fill(QColor(15, 35, 28, 255));

    QPainter painter(&imagem);

    painter.setRenderHint(QPainter::Antialiasing);

    painter.setBrush(QColor(15, 35, 28, 255));
    painter.setPen(QColor(255, 255, 255, 100));

    painter.drawRoundedRect(5, 5, 502, 190, 25, 25);

    // Título
    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", 22, QFont::Bold));

    painter.drawText(25, 65, titulo);

    // Valor recebido pelo MQTT
    painter.setFont(QFont("Arial", 48, QFont::Bold));

    painter.drawText(
        25,
        140,
        valor + unidade
        );

    painter.end();

    // Salva com nome exclusivo para evitar cache da textura
    QString caminho =
        QCoreApplication::applicationDirPath()
        + QString("/indicador_atualizado_%1.png")
              .arg(++m_contadorImagens);

    if (!imagem.save(caminho)) {
        qWarning() << "Não foi possível salvar:" << caminho;
        return;
    }

    // Atualiza a textura do card 3D
    textura->setSource(QUrl::fromLocalFile(caminho));

    qDebug() << "Indicador atualizado:" << titulo
             << valor + unidade;
}
