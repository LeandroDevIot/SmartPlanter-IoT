#include "mainwindow.h"

#include <QWidget>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QFile>
#include <QVector>
#include <QDebug>
#include <QUrl>
#include <QColor>
#include <QVector3D>
#include <QImage>
#include <QPainter>
#include <QFont>
#include <QMargins>
#include <QQuaternion>
#include <QDateTime>
#include <QDate>
#include <QPen>
#include <QSqlError>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QJsonObject>
#include <QJsonDocument>

#include <Qt3DRender/QCamera>
#include <Qt3DRender/QCameraLens>
#include <Qt3DRender/QMesh>
#include <Qt3DRender/QRenderSettings>
#include <Qt3DRender/QDirectionalLight>
#include <Qt3DRender/QTexture>
#include <Qt3DRender/QObjectPicker>
#include <Qt3DRender/QPickEvent>

#include <Qt3DExtras/QForwardRenderer>
#include <Qt3DExtras/QPhongMaterial>
#include <Qt3DExtras/QPlaneMesh>
#include <Qt3DExtras/QTextureMaterial>
#include <Qt3DLogic/QFrameAction>

namespace {
constexpr float INCLINACAO_PAINEIS_X = 76.5f;
constexpr int JANELA_GRAFICO_SEGUNDOS = 300;
constexpr int LIMITE_SOLO_SECO = 630;
constexpr int LIMITE_SOLO_UMIDO = 680;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    if (!m_dirTexturas.isValid()) {
        qWarning() << "Falha ao criar diretório temporário para texturas.";
    }

    // 1. Banco de dados
    if (!conectarBancoDados()) {
        qWarning() << "Aplicação iniciou sem conexão com o banco.";
    } else {
        m_plantaRepository = new PlantaRepository(m_bancoDados);
        m_plantaRepository->inicializarTabelaHistoricoBomba();
        carregarPlantas();
    }

    // 2. Configuração MQTT (com reconexão automática e sincronização)
    m_mqttClient = new MqttClient(this);

    connect(m_mqttClient, &MqttClient::mensagemRecebida,
            this, &MainWindow::atualizarDados);

    connect(m_mqttClient, &MqttClient::conectado,
            this, &MainWindow::sincronizarCultivoAtivoComEsp32);

    // 3. Janela 3D
    m_view = new Qt3DExtras::Qt3DWindow();
    m_view->defaultFrameGraph()->setClearColor(QColor(0x1E, 0x1E, 0x1E));
    // Renderização contínua garante que a rotação do vaso funcione em RHI e software GL (Raspberry Pi)
    m_view->renderSettings()->setRenderPolicy(Qt3DRender::QRenderSettings::Always);

    m_container3D = QWidget::createWindowContainer(m_view, this);
    setCentralWidget(m_container3D);

    // 4. Câmera adaptativa (detecta display compacto 3.5" 480x320 vs monitor HDMI)
    Qt3DRender::QCamera *camera = m_view->camera();
    float aspectRatio = 16.0f / 9.0f;
    float cameraZ = 7.5f;
    if (QScreen *tela = QGuiApplication::primaryScreen()) {
        const QSize tam = tela->geometry().size();
        if (tam.width() > 0 && tam.height() > 0) {
            aspectRatio = static_cast<float>(tam.width()) / static_cast<float>(tam.height());
            m_telaCompacta = (tam.width() <= 800 || tam.height() <= 480);
            if (m_telaCompacta) {
                cameraZ = 7.15f; // Enquadramento próximo para máxima legibilidade na tela 3.5"
            } else if (aspectRatio < 1.6f) {
                cameraZ = 8.4f;
            }
        }
    }
    camera->lens()->setPerspectiveProjection(45.0f, aspectRatio, 0.1f, 100.0f);
    camera->setPosition(QVector3D(0.0f, 2.2f, cameraZ));
    camera->setViewCenter(QVector3D(0.0f, 0.4f, 0.0f));

    // 5. Raiz da cena 3D
    auto *rootEntity = new Qt3DCore::QEntity();

    // 6. Gráfico de irrigação (configuração offscreen limpa)
    configurarGraficoBomba();

    // =====================================================
    // LAYOUT SIMÉTRICO (ADAPTADO PARA MONITOR 16:9 OU DISPLAY 3.5" 480x320)
    // =====================================================
    const float colEsqX   = m_telaCompacta ? -2.42f : -2.85f;
    const float colDirX   = m_telaCompacta ?  2.68f :  3.10f;
    const float largEsq   = m_telaCompacta ?  3.05f :  2.50f;
    const float altGraf   = m_telaCompacta ?  1.55f :  1.20f;
    const float altCult   = m_telaCompacta ?  2.00f :  1.65f;
    const float largCard  = m_telaCompacta ?  2.40f :  2.00f;
    const float altCard   = m_telaCompacta ?  0.86f :  0.72f;
    const float largBotao = m_telaCompacta ?  3.20f :  2.80f;
    const float altBotao  = m_telaCompacta ?  0.68f :  0.58f;

    // Coluna Esquerda - Gráfico de Irrigação
    criarPlanoTexturizado(
        rootEntity,
        largEsq,
        altGraf,
        QVector3D(colEsqX, m_telaCompacta ? 1.56f : 1.45f, 0.0f),
        &m_texturaGraficoBomba);

    // Coluna Esquerda - Painel Controle do Cultivo
    criarPlanoTexturizado(
        rootEntity,
        largEsq,
        altCult,
        QVector3D(colEsqX, m_telaCompacta ? -0.36f : -0.35f, 0.0f),
        &m_texturaPainelPlantio);

    // Coluna Direita - 4 Indicadores alinhados
    criarPlanoTexturizado(
        rootEntity,
        largCard,
        altCard,
        QVector3D(colDirX, m_telaCompacta ? 1.82f : 1.65f, 0.0f),
        &m_texturaTemperatura);

    criarPlanoTexturizado(
        rootEntity,
        largCard,
        altCard,
        QVector3D(colDirX, m_telaCompacta ? 0.86f : 0.75f, 0.0f),
        &m_texturaUmidadeAr);

    criarPlanoTexturizado(
        rootEntity,
        largCard,
        altCard,
        QVector3D(colDirX, m_telaCompacta ? -0.10f : -0.15f, 0.0f),
        &m_texturaUmidadeSolo);

    criarPlanoTexturizado(
        rootEntity,
        largCard,
        altCard,
        QVector3D(colDirX, m_telaCompacta ? -1.06f : -1.05f, 0.0f),
        &m_texturaCooler);

    // Texturas iniciais (aguardando leitura real do ESP32)
    atualizarCard(m_texturaTemperatura, "temperatura", "TEMPERATURA DO AR", "--");
    atualizarCard(m_texturaUmidadeAr, "umidade_ar", "UMIDADE DO AR", "--");
    atualizarCard(m_texturaUmidadeSolo, "umidade_solo", "UMIDADE DO SOLO", "--");
    atualizarCard(m_texturaCooler, "cooler", "COOLER", "DESLIGADO", "", QColor(180, 200, 190));
    carregarHistoricoBombaSalvo();
    renderizarGraficoBomba();

    // =====================================================
    // FUNDO DO CENÁRIO
    // =====================================================
    auto *fundoEntity = new Qt3DCore::QEntity(rootEntity);
    auto *fundoMesh = new Qt3DExtras::QPlaneMesh();
    fundoMesh->setWidth(22.0f);
    fundoMesh->setHeight(14.4f);

    auto *fundoTextura = new Qt3DRender::QTextureLoader(fundoEntity);
    fundoTextura->setGenerateMipMaps(false);
    fundoTextura->setMinificationFilter(Qt3DRender::QAbstractTexture::Linear);
    fundoTextura->setMagnificationFilter(Qt3DRender::QAbstractTexture::Linear);
    fundoTextura->setSource(QUrl("qrc:/fundo_cultivo.png"));
    fundoTextura->setMirrored(false);

    auto *fundoMaterial = new Qt3DExtras::QTextureMaterial();
    fundoMaterial->setTexture(fundoTextura);

    auto *fundoTransform = new Qt3DCore::QTransform();
    fundoTransform->setTranslation(QVector3D(0.0f, 1.6f, -5.0f));
    fundoTransform->setRotationX(INCLINACAO_PAINEIS_X);

    fundoEntity->addComponent(fundoMesh);
    fundoEntity->addComponent(fundoMaterial);
    fundoEntity->addComponent(fundoTransform);

    // =====================================================
    // ILUMINAÇÃO
    // =====================================================
    auto *lightEntity = new Qt3DCore::QEntity(rootEntity);
    auto *light = new Qt3DRender::QDirectionalLight(lightEntity);
    light->setColor(Qt::white);
    light->setIntensity(0.9f);
    light->setWorldDirection(QVector3D(-0.5f, -1.0f, -0.8f));
    lightEntity->addComponent(light);

    // =====================================================
    // GRUPO DO VASO E DA AREIA
    // =====================================================
    auto *conjuntoEntity = new Qt3DCore::QEntity(rootEntity);
    m_modeloTransform = new Qt3DCore::QTransform();
    const float escalaVaso = m_telaCompacta ? 0.45f : 0.55f;
    m_modeloTransform->setScale(escalaVaso);
    if (m_telaCompacta) {
        m_modeloTransform->setTranslation(QVector3D(0.28f, 0.05f, 0.0f));
    }
    m_modeloTransform->setRotation(QQuaternion::fromEulerAngles(12.0f, 0.0f, 0.0f));
    conjuntoEntity->addComponent(m_modeloTransform);

    // Animação sincronizada 1:1 com cada frame renderizado pelo Qt 3D (elimina engasgos de timer/VSync)
    auto *frameAction = new Qt3DLogic::QFrameAction(conjuntoEntity);
    connect(frameAction, &Qt3DLogic::QFrameAction::triggered, this, [this](float dt) {
        const float deltaSeg = qBound(0.0f, dt, 0.05f);
        m_rotY += 15.0f * deltaSeg;
        if (m_rotY >= 360.0f) {
            m_rotY -= 360.0f;
        }
        m_modeloTransform->setRotation(
            QQuaternion::fromEulerAngles(12.0f, m_rotY, 0.0f));
    });
    conjuntoEntity->addComponent(frameAction);

    const QString appDir = QCoreApplication::applicationDirPath();

    auto carregarMalha = [this, &appDir, escalaVaso](const QString &nomeArquivo) -> Qt3DRender::QMesh * {
        auto *mesh = new Qt3DRender::QMesh();

        connect(mesh, &Qt3DRender::QMesh::statusChanged, this,
                [this, nomeArquivo, escalaVaso](Qt3DRender::QMesh::Status status) {
                    if (status == Qt3DRender::QMesh::Ready) {
                        m_modeloTransform->setScale(escalaVaso + 0.0001f);
                        m_modeloTransform->setScale(escalaVaso);
                    } else if (status == Qt3DRender::QMesh::Error) {
                        qWarning() << "Falha ao carregar malha 3D:" << nomeArquivo;
                    }
                });

        if (QFile::exists(":/" + nomeArquivo)) {
            mesh->setSource(QUrl("qrc:/" + nomeArquivo));
        } else if (QFile::exists(appDir + "/" + nomeArquivo)) {
            mesh->setSource(QUrl::fromLocalFile(appDir + "/" + nomeArquivo));
        } else {
            qWarning() << "Arquivo 3D nao encontrado:" << appDir + "/" + nomeArquivo;
        }

        return mesh;
    };

    // Vaso
    auto *vasoEntity = new Qt3DCore::QEntity(conjuntoEntity);
    auto *vasoMaterial = new Qt3DExtras::QPhongMaterial();
    vasoMaterial->setDiffuse(QColor(0xC8, 0x6D, 0x51));
    vasoMaterial->setAmbient(QColor(0x4A, 0x28, 0x1E));
    vasoMaterial->setShininess(0.0f);
    vasoEntity->addComponent(carregarMalha("vaso.obj"));
    vasoEntity->addComponent(vasoMaterial);

    // Areia
    auto *areiaEntity = new Qt3DCore::QEntity(conjuntoEntity);
    auto *areiaMaterial = new Qt3DExtras::QPhongMaterial();
    areiaMaterial->setDiffuse(QColor(0xD9, 0xB3, 0x82));
    areiaMaterial->setAmbient(QColor(0x52, 0x43, 0x30));
    areiaMaterial->setShininess(0.0f);
    areiaEntity->addComponent(carregarMalha("areia.obj"));
    areiaEntity->addComponent(areiaMaterial);

    // =====================================================
    // SELETOR DE SEMENTES (CENTRALIZADO NA BASE, SEM SOBREPOSIÇÃO)
    // =====================================================
    m_seletorPlantaEntity = criarPlanoTexturizado(
        rootEntity,
        largBotao,
        altBotao,
        QVector3D(0.0f, -2.05f, 0.0f),
        &m_texturaSeletorPlanta);

    auto *pickerSeletor = new Qt3DRender::QObjectPicker(m_seletorPlantaEntity);
    pickerSeletor->setHoverEnabled(false); // Evita raycast contínuo na CPU do Raspberry Pi
    m_seletorPlantaEntity->addComponent(pickerSeletor);

    connect(pickerSeletor, &Qt3DRender::QObjectPicker::clicked, this,
            [this](Qt3DRender::QPickEvent *evento) {
                Q_UNUSED(evento);

                if (m_plantas.isEmpty()) {
                    QMessageBox::warning(
                        this,
                        "Sem plantas cadastradas",
                        "Nenhuma semente foi encontrada no banco de dados.");
                    return;
                }

                QStringList nomesPlantas;
                nomesPlantas.reserve(m_plantas.size());
                for (const Planta &planta : m_plantas) {
                    nomesPlantas.append(planta.nome);
                }

                bool confirmado = false;
                const QString sementeSelecionada = QInputDialog::getItem(
                    this,
                    "Selecionar semente",
                    "Escolha a planta para o cultivo:",
                    nomesPlantas,
                    0,
                    false,
                    &confirmado);

                if (!confirmado || sementeSelecionada.isEmpty()) {
                    return;
                }

                for (const Planta &planta : m_plantas) {
                    if (planta.nome == sementeSelecionada) {
                        m_plantaSelecionadaId = planta.id;
                        m_nomePlantaSelecionada = planta.nome;
                        break;
                    }
                }

                const QMessageBox::StandardButton resposta = QMessageBox::question(
                    this,
                    "Iniciar cultivo",
                    "Deseja iniciar o cultivo de " + sementeSelecionada
                        + " na fase Germinação?\n"
                        + "(Caso exista um cultivo ativo, ele será encerrado.)",
                    QMessageBox::Yes | QMessageBox::No);

                if (resposta == QMessageBox::Yes) {
                    iniciarNovoCultivo();
                }
            });

    // Imagem do botão seletor (resolução otimizada para a GPU VC4)
    QImage imagemSeletor(512, 108, QImage::Format_RGBA8888);
    imagemSeletor.fill(QColor(15, 38, 30, 255));

    QPainter painterSeletor(&imagemSeletor);
    painterSeletor.setRenderHint(QPainter::Antialiasing);
    painterSeletor.setPen(QPen(QColor(120, 210, 160, 220), 2));
    painterSeletor.setBrush(QColor(15, 38, 30, 255));
    painterSeletor.drawRoundedRect(3, 3, 506, 102, 14, 14);
    painterSeletor.setPen(Qt::white);
    painterSeletor.setFont(QFont("Arial", m_telaCompacta ? 24 : 18, QFont::Bold));
    painterSeletor.drawText(imagemSeletor.rect(), Qt::AlignCenter, "SELECIONE UMA SEMENTE");
    painterSeletor.end();

    atualizarTexturaComImagem(m_texturaSeletorPlanta, "seletor_planta", imagemSeletor);

    // Finaliza a cena 3D
    m_view->setRootEntity(rootEntity);

    atualizarPainelPlantio();
}

MainWindow::~MainWindow()
{
    delete m_visualizadorGrafico;
    delete m_plantaRepository;

    if (m_bancoDados.isOpen()) {
        m_bancoDados.close();
    }
    const QString nomeConexao = m_bancoDados.connectionName();
    m_bancoDados = QSqlDatabase();
    if (!nomeConexao.isEmpty()) {
        QSqlDatabase::removeDatabase(nomeConexao);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (isFullScreen()) {
            showNormal();
        } else {
            showFullScreen();
        }
        return;
    }
    QMainWindow::keyPressEvent(event);
}

Qt3DCore::QEntity *MainWindow::criarPlanoTexturizado(
    Qt3DCore::QEntity *parent,
    float largura,
    float altura,
    const QVector3D &posicao,
    Qt3DRender::QTextureLoader **outTextura)
{
    auto *entity = new Qt3DCore::QEntity(parent);

    auto *mesh = new Qt3DExtras::QPlaneMesh();
    mesh->setWidth(largura);
    mesh->setHeight(altura);

    auto *textura = new Qt3DRender::QTextureLoader(entity);
    textura->setGenerateMipMaps(false);
    textura->setMinificationFilter(Qt3DRender::QAbstractTexture::Linear);
    textura->setMagnificationFilter(Qt3DRender::QAbstractTexture::Linear);
    textura->setMirrored(false);

    auto *material = new Qt3DExtras::QTextureMaterial();
    material->setTexture(textura);

    auto *transform = new Qt3DCore::QTransform();
    transform->setTranslation(posicao);
    transform->setRotationX(INCLINACAO_PAINEIS_X);

    entity->addComponent(mesh);
    entity->addComponent(material);
    entity->addComponent(transform);

    if (outTextura) {
        *outTextura = textura;
    }

    return entity;
}

void MainWindow::atualizarTexturaComImagem(
    Qt3DRender::QTextureLoader *textura,
    const QString &chave,
    const QImage &imagem)
{
    if (!textura || !m_dirTexturas.isValid()) {
        return;
    }

    // Alterna entre dois arquivos BMP sem compressão por textura (_a / _b) em tmpfs/temp:
    // evita compressão zlib (PNG) na CPU do Raspberry Pi e elimina engasgos a cada leitura MQTT.
    const bool usarB = m_slotTexturaAlternado.value(chave, false);
    m_slotTexturaAlternado.insert(chave, !usarB);

    const QString sufixoAtual = usarB ? "_b.bmp" : "_a.bmp";
    const QString sufixoAnterior = usarB ? "_a.bmp" : "_b.bmp";

    const QString caminhoAtual = m_dirTexturas.filePath(chave + sufixoAtual);
    const QString caminhoAnterior = m_dirTexturas.filePath(chave + sufixoAnterior);

    if (!imagem.save(caminhoAtual, "BMP")) {
        qWarning() << "Falha ao salvar textura temporária:" << caminhoAtual;
        return;
    }

    textura->setSource(QUrl::fromLocalFile(caminhoAtual));

    if (QFile::exists(caminhoAnterior)) {
        QFile::remove(caminhoAnterior);
    }
}

bool MainWindow::conectarBancoDados()
{
    m_bancoDados = QSqlDatabase::addDatabase("QSQLITE", "conexao_smartplanter");

#ifdef Q_OS_WIN
    const QString caminhoBanco = "C:/Users/leand/smartplanter.db";
#else
    QString caminhoBanco = QCoreApplication::applicationDirPath() + "/database/smartplanter.db";
    if (!QFile::exists(caminhoBanco)) {
        caminhoBanco = "/home/po/SmartPlanter-Iot/database/smartplanter.db";
    }
#endif

    m_bancoDados.setDatabaseName(caminhoBanco);

    if (!m_bancoDados.open()) {
        qWarning() << "Erro ao conectar ao SQLite:" << m_bancoDados.lastError().text();
        return false;
    }

    qDebug() << "Banco SQLite conectado:" << m_bancoDados.databaseName();
    return true;
}

void MainWindow::carregarPlantas()
{
    if (!m_plantaRepository) {
        return;
    }

    bool sucesso = false;
    m_plantas = m_plantaRepository->listarTodas(sucesso);

    if (!sucesso) {
        qWarning() << "Não foi possível carregar a lista de plantas.";
    } else {
        qDebug() << "Plantas carregadas:" << m_plantas.size();
    }
}

void MainWindow::configurarGraficoBomba()
{
    m_graficoBomba = new QChart();
    m_graficoBomba->setTitle(m_telaCompacta ? "IRRIGAÇÃO" : "IRRIGAÇÃO (BOMBA)");
    m_graficoBomba->legend()->hide();
    m_graficoBomba->setAnimationOptions(QChart::NoAnimation);
    m_graficoBomba->setBackgroundBrush(QColor(15, 35, 28));
    m_graficoBomba->setBackgroundPen(Qt::NoPen);
    m_graficoBomba->setTitleBrush(Qt::white);
    m_graficoBomba->setTitleFont(QFont("Arial", m_telaCompacta ? 22 : 13, QFont::Bold));
    m_graficoBomba->setMargins(QMargins(6, 4, 10, 4));

    m_serieBomba = new QLineSeries();
    QPen penSerie(QColor(80, 225, 145));
    penSerie.setWidth(m_telaCompacta ? 5 : 2);
    m_serieBomba->setPen(penSerie);
    m_graficoBomba->addSeries(m_serieBomba);

    m_eixoEstado = new QValueAxis();
    m_eixoEstado->setRange(0, 1);
    m_eixoEstado->setTickCount(2);
    m_eixoEstado->setLabelFormat("%d");
    m_eixoEstado->setLabelsColor(Qt::white);
    m_eixoEstado->setLabelsFont(QFont("Arial", m_telaCompacta ? 16 : 9, QFont::Bold));
    m_eixoEstado->setGridLineColor(QColor(255, 255, 255, 45));
    m_graficoBomba->addAxis(m_eixoEstado, Qt::AlignLeft);
    m_serieBomba->attachAxis(m_eixoEstado);

    m_eixoTempo = new QDateTimeAxis();
    m_eixoTempo->setFormat(m_telaCompacta ? "HH:mm" : "HH:mm:ss");
    m_eixoTempo->setTickCount(m_telaCompacta ? 3 : 4);
    m_eixoTempo->setLabelsColor(Qt::white);
    m_eixoTempo->setLabelsFont(QFont("Arial", m_telaCompacta ? 15 : 8, QFont::Bold));
    m_eixoTempo->setGridLineColor(QColor(255, 255, 255, 45));

    const QDateTime agora = QDateTime::currentDateTime();
    m_eixoTempo->setRange(agora.addSecs(-JANELA_GRAFICO_SEGUNDOS), agora);

    m_graficoBomba->addAxis(m_eixoTempo, Qt::AlignBottom);
    m_serieBomba->attachAxis(m_eixoTempo);

    m_visualizadorGrafico = new QChartView(m_graficoBomba);
    m_visualizadorGrafico->setRenderHint(QPainter::Antialiasing);
    m_visualizadorGrafico->setFixedSize(560, 270);
    m_visualizadorGrafico->setStyleSheet("background-color: rgb(15, 35, 28); border: none;");
    m_graficoBomba->resize(560, 270);

    // Atualiza a linha do tempo do gráfico a cada 5s para não congelar quando a bomba fica ociosa
    m_timerGrafico = new QTimer(this);
    m_timerGrafico->setInterval(5000);
    connect(m_timerGrafico, &QTimer::timeout, this, [this]() {
        if (m_estadoGraficoInicializado) {
            atualizarGraficoBomba();
        }
    });
    m_timerGrafico->start();
}

void MainWindow::carregarHistoricoBombaSalvo()
{
    if (!m_plantaRepository) {
        return;
    }

    const qint64 agora = QDateTime::currentMSecsSinceEpoch();
    const qint64 inicioJanela = agora - static_cast<qint64>(JANELA_GRAFICO_SEGUNDOS) * 1000LL;

    bool sucesso = false;
    const QList<QPair<qint64, int>> eventos =
        m_plantaRepository->carregarHistoricoBomba(inicioJanela, sucesso);

    if (sucesso && !eventos.isEmpty()) {
        m_historicoBomba = eventos;
        m_bombaLigada = (m_historicoBomba.last().second != 0);
        m_estadoGraficoInicializado = true;
        atualizarGraficoBomba();
        qDebug() << "Histórico da bomba restaurado do SQLite:" << m_historicoBomba.size() << "eventos.";
    }
}

void MainWindow::renderizarGraficoBomba()
{
    if (!m_visualizadorGrafico || !m_graficoBomba || !m_texturaGraficoBomba) {
        return;
    }

    QImage imagemGrafico(560, 270, QImage::Format_RGBA8888);
    imagemGrafico.fill(QColor(15, 35, 28, 255));

    m_visualizadorGrafico->resize(560, 270);
    m_graficoBomba->resize(560, 270);
    m_visualizadorGrafico->ensurePolished();

    QPainter painter(&imagemGrafico);
    painter.setRenderHint(QPainter::Antialiasing);

    m_visualizadorGrafico->scene()->render(
        &painter,
        QRectF(4, 4, 552, 262),
        m_visualizadorGrafico->scene()->sceneRect());

    // Borda padronizada com os demais cards
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 110), 2));
    painter.drawRoundedRect(3, 3, 554, 264, 14, 14);
    painter.end();

    atualizarTexturaComImagem(m_texturaGraficoBomba, "grafico_bomba", imagemGrafico);
}

void MainWindow::atualizarDados(const QString &topico, const QString &mensagem)
{
    if (topico == "smartplanter/umidade_ar") {
        bool ok = false;
        const double val = mensagem.toDouble(&ok);
        const QString texto = ok ? QString::number(val, 'f', 1) + "%" : mensagem + "%";

        atualizarCard(m_texturaUmidadeAr, "umidade_ar", "UMIDADE DO AR", texto);

    } else if (topico == "smartplanter/temperatura_ar") {
        bool ok = false;
        const double val = mensagem.toDouble(&ok);
        const QString texto = ok ? QString::number(val, 'f', 1) + " °C" : mensagem + " °C";

        atualizarCard(m_texturaTemperatura, "temperatura", "TEMPERATURA DO AR", texto);

    } else if (topico == "smartplanter/umidade_solo") {
        bool ok = false;
        const int leitura = mensagem.toInt(&ok);
        QString subtitulo;
        QColor corValor = Qt::white;

        if (ok) {
            if (leitura <= LIMITE_SOLO_SECO) {
                subtitulo = "SOLO SECO";
                corValor = QColor(255, 165, 90);
            } else if (leitura >= LIMITE_SOLO_UMIDO) {
                subtitulo = "SOLO ÚMIDO";
                corValor = QColor(100, 230, 155);
            } else {
                subtitulo = "FAIXA IDEAL";
                corValor = QColor(170, 235, 200);
            }
        }

        atualizarCard(
            m_texturaUmidadeSolo,
            "umidade_solo",
            "UMIDADE DO SOLO (ADC)",
            ok ? QString::number(leitura) : mensagem,
            subtitulo,
            corValor);

    } else if (topico == "smartplanter/estado_bomba") {
        bool novoEstado = false;
        if (mensagem == "LIGADA") {
            novoEstado = true;
        } else if (mensagem == "DESLIGADA") {
            novoEstado = false;
        } else {
            return;
        }

        const qint64 agora = QDateTime::currentMSecsSinceEpoch();
        if (!m_estadoGraficoInicializado || novoEstado != m_bombaLigada) {
            m_bombaLigada = novoEstado;
            m_estadoGraficoInicializado = true;
            m_historicoBomba.append(qMakePair(agora, m_bombaLigada ? 1 : 0));

            if (m_plantaRepository) {
                int cultivoId = 0;
                Cultivo cultivoAtivo;
                bool okCultivo = false;
                if (m_plantaRepository->obterCultivoAtivo(cultivoAtivo, okCultivo) && okCultivo) {
                    cultivoId = cultivoAtivo.id;
                }
                m_plantaRepository->registrarEventoBomba(cultivoId, agora, m_bombaLigada);
            }

            atualizarGraficoBomba();
        }

    } else if (topico == "smartplanter/estado_cooler") {
        if (mensagem == "LIGADO") {
            atualizarCard(
                m_texturaCooler,
                "cooler",
                "COOLER",
                "LIGADO",
                "RESFRIANDO",
                QColor(100, 225, 255));
        } else if (mensagem == "DESLIGADO") {
            atualizarCard(
                m_texturaCooler,
                "cooler",
                "COOLER",
                "DESLIGADO",
                "EM ESPERA",
                QColor(180, 200, 190));
        }
    }
}

void MainWindow::atualizarGraficoBomba()
{
    const qint64 agora = QDateTime::currentMSecsSinceEpoch();
    const qint64 inicioJanela = agora - static_cast<qint64>(JANELA_GRAFICO_SEGUNDOS) * 1000LL;

    // Remove transições muito antigas, preservando sempre a última anterior ao início da janela
    while (m_historicoBomba.size() > 1 && m_historicoBomba.at(1).first <= inicioJanela) {
        m_historicoBomba.removeFirst();
    }

    QVector<QPointF> pontos;
    if (!m_historicoBomba.isEmpty()) {
        int estadoCorrente = m_historicoBomba.first().second;
        pontos.append(QPointF(inicioJanela, estadoCorrente));

        for (const auto &evento : m_historicoBomba) {
            if (evento.first > inicioJanela && evento.first <= agora) {
                // Degrau quadrado exato: prolonga estado anterior até o instante da troca
                pontos.append(QPointF(evento.first, estadoCorrente));
                estadoCorrente = evento.second;
                pontos.append(QPointF(evento.first, estadoCorrente));
            }
        }

        // Prolonga o estado atual até a borda direita ("agora")
        pontos.append(QPointF(agora, estadoCorrente));
    }

    m_serieBomba->replace(pontos);

    const QDateTime fim = QDateTime::fromMSecsSinceEpoch(agora);
    m_eixoTempo->setRange(fim.addSecs(-JANELA_GRAFICO_SEGUNDOS), fim);

    renderizarGraficoBomba();
}

void MainWindow::atualizarPainelPlantio()
{
    QString plantaNome = "Nenhuma";
    QString dataPlantio = "Não iniciado";
    QString diasCultivo = "0";
    QString faseCultivo = "Não iniciada";
    QString statusCultivo = "Aguardando plantio";

    if (m_plantaRepository != nullptr) {
        Cultivo cultivo;
        bool sucesso = false;
        const bool encontrado = m_plantaRepository->obterCultivoAtivo(cultivo, sucesso);

        if (!sucesso) {
            statusCultivo = "Erro ao consultar banco";
        } else if (encontrado) {
            plantaNome = cultivo.plantaNome.isEmpty() ? "Sem nome" : cultivo.plantaNome;
            dataPlantio = cultivo.dataInicio;

            const QDate dataInicio = QDate::fromString(cultivo.dataInicio, "yyyy-MM-dd");
            if (dataInicio.isValid()) {
                const int dias = qMax(0, static_cast<int>(dataInicio.daysTo(QDate::currentDate())));
                diasCultivo = QString::number(dias);
            } else {
                diasCultivo = "Data inválida";
            }

            faseCultivo = cultivo.faseAtual.isEmpty() ? "Não definida" : cultivo.faseAtual;
            statusCultivo = cultivo.status;
        }
    }

    QImage image(512, 338, QImage::Format_RGBA8888);
    image.fill(QColor(15, 35, 28, 255));

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);

    painter.setPen(QPen(QColor(255, 255, 255, 110), 2));
    painter.setBrush(QColor(15, 35, 28, 255));
    painter.drawRoundedRect(3, 3, 506, 332, 16, 16);

    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", m_telaCompacta ? 29 : 19, QFont::Bold));
    painter.drawText(18, m_telaCompacta ? 46 : 44, m_telaCompacta ? "CONTROLE CULTIVO" : "CONTROLE DO CULTIVO");

    painter.setPen(QColor(255, 255, 255, 60));
    painter.drawLine(18, 58, 494, 58);

    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", m_telaCompacta ? 26 : 15, m_telaCompacta ? QFont::Bold : QFont::Normal));
    painter.drawText(18, 108, "Planta: " + plantaNome);
    painter.drawText(18, 158, (m_telaCompacta ? "Plantio: " : "Data do plantio: ") + dataPlantio);
    painter.drawText(18, 208, (m_telaCompacta ? "Dias: " : "Dias de cultivo: ") + diasCultivo);
    painter.drawText(18, 258, "Fase: " + faseCultivo);

    const QColor corStatus = (statusCultivo == "ATIVO")
                                 ? QColor(100, 230, 155)
                                 : QColor(230, 230, 230);
    painter.setPen(corStatus);
    painter.setFont(QFont("Arial", m_telaCompacta ? 26 : 15, QFont::Bold));
    painter.drawText(18, 308, "Status: " + statusCultivo);

    painter.end();

    atualizarTexturaComImagem(m_texturaPainelPlantio, "painel_plantio", image);
}

void MainWindow::atualizarCard(
    Qt3DRender::QTextureLoader *textura,
    const QString &chave,
    const QString &titulo,
    const QString &valor,
    const QString &subtitulo,
    const QColor &corValor)
{
    if (!textura) {
        qWarning() << "Textura não encontrada:" << titulo;
        return;
    }

    // Evita redesenhar e recarregar textura na GPU quando o valor recebido é idêntico ao anterior
    const QString assinatura = titulo + "|" + valor + "|" + subtitulo + "|" + corValor.name();
    if (m_ultimosValoresCard.value(chave) == assinatura) {
        return;
    }
    m_ultimosValoresCard.insert(chave, assinatura);

    QImage imagem(384, 138, QImage::Format_RGB32);
    imagem.fill(QColor(15, 35, 28, 255));

    QPainter painter(&imagem);
    painter.setRenderHint(QPainter::Antialiasing);

    painter.setBrush(QColor(15, 35, 28, 255));
    painter.setPen(QPen(QColor(255, 255, 255, 110), 2));
    painter.drawRoundedRect(3, 3, 378, 132, 15, 15);

    painter.setPen(QColor(215, 230, 222));
    painter.setFont(QFont("Arial", m_telaCompacta ? 20 : 14, QFont::Bold));
    painter.drawText(14, m_telaCompacta ? 33 : 38, titulo);

    painter.setPen(corValor);
    painter.setFont(QFont("Arial", m_telaCompacta ? 38 : 28, QFont::Bold));
    painter.drawText(14, m_telaCompacta ? 86 : 92, valor);

    if (!subtitulo.isEmpty()) {
        painter.setPen(QColor(200, 225, 212));
        painter.setFont(QFont("Arial", m_telaCompacta ? 22 : 11, QFont::Bold));
        painter.drawText(14, m_telaCompacta ? 124 : 120, subtitulo);
    }

    painter.end();

    atualizarTexturaComImagem(textura, chave, imagem);
}

void MainWindow::publicarCultivoAtivo(const Cultivo &cultivo)
{
    if (!m_mqttClient || !m_mqttClient->estaConectado()) {
        return;
    }

    QJsonObject mensagem;
    mensagem["cultivo_id"] = cultivo.id;
    mensagem["fase_id"] = cultivo.faseAtualId;

    const QString mensagemJson =
        QString::fromUtf8(QJsonDocument(mensagem).toJson(QJsonDocument::Compact));

    // Publica como retido (true) para que o ESP32 sempre receba o estado atual ao reconectar
    m_mqttClient->publicar("smartplanter/cultivo/fase", mensagemJson, true);
}

void MainWindow::sincronizarCultivoAtivoComEsp32()
{
    if (!m_plantaRepository || !m_mqttClient || !m_mqttClient->estaConectado()) {
        return;
    }

    Cultivo cultivo;
    bool sucesso = false;
    const bool encontrado = m_plantaRepository->obterCultivoAtivo(cultivo, sucesso);

    if (!sucesso) {
        return;
    }

    if (encontrado) {
        publicarCultivoAtivo(cultivo);
    } else {
        QJsonObject semCultivo;
        semCultivo["cultivo_id"] = 0;
        semCultivo["fase_id"] = 0;
        const QString json =
            QString::fromUtf8(QJsonDocument(semCultivo).toJson(QJsonDocument::Compact));
        m_mqttClient->publicar("smartplanter/cultivo/fase", json, true);
    }
}

void MainWindow::iniciarNovoCultivo()
{
    if (m_plantaSelecionadaId <= 0) {
        qWarning() << "Selecione uma semente antes de iniciar o cultivo.";
        return;
    }

    if (!m_plantaRepository) {
        QMessageBox::warning(this, "Erro", "Banco de dados indisponível.");
        return;
    }

    bool confirmado = false;
    const QString identificacaoVaso = QInputDialog::getText(
        this,
        "Iniciar cultivo",
        "Identificação do vaso:",
        QLineEdit::Normal,
        "Vaso 01",
        &confirmado);

    if (!confirmado || identificacaoVaso.trimmed().isEmpty()) {
        return;
    }

    const QString dataInicio = QDate::currentDate().toString("yyyy-MM-dd");

    const bool sucesso = m_plantaRepository->iniciarCultivo(
        m_plantaSelecionadaId,
        identificacaoVaso.trimmed(),
        dataInicio);

    if (!sucesso) {
        QMessageBox::warning(
            this,
            "Erro",
            "Não foi possível iniciar o cultivo.\nVerifique se a fase 'Germinação' está cadastrada para esta planta.");
        return;
    }

    Cultivo cultivo;
    bool consultaSucesso = false;
    if (m_plantaRepository->obterCultivoAtivo(cultivo, consultaSucesso) && consultaSucesso) {
        publicarCultivoAtivo(cultivo);
    }

    atualizarPainelPlantio();

    QMessageBox::information(
        this,
        "Cultivo iniciado",
        "O cultivo de " + m_nomePlantaSelecionada
            + " foi iniciado na fase Germinação!");
}
