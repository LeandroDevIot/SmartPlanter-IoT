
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


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    // 1. Configuração MQTT
    m_mqttClient = new MqttClient(this);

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

    m_view->installEventFilter(this);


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
        QVector3D(-2.3f, 1.5f, 0.0f)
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
        QVector3D(-2.3f, 0.5f, 0.0f)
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
    m_modeloTransform->setRotationX(m_rotX);

    conjuntoEntity->addComponent(m_modeloTransform);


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


// =========================================================
// EVENTOS DO MOUSE - ROTAÇÃO DO VASO
// =========================================================

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view) {

        if (event->type() == QEvent::MouseButtonPress) {

            auto *mouseEvent =
                static_cast<QMouseEvent *>(event);

            m_ultimaPos = mouseEvent->pos();
            m_arrastando = true;

            return true;
        }


        if (event->type() == QEvent::MouseMove && m_arrastando) {

            auto *mouseEvent =
                static_cast<QMouseEvent *>(event);

            QPoint delta =
                mouseEvent->pos() - m_ultimaPos;

            if (delta.manhattanLength() < 10) {
                return false;
            }

            m_rotY += delta.x() * 0.6f;
            m_rotX += delta.y() * 0.6f;

            m_modeloTransform->setRotationX(m_rotX);
            m_modeloTransform->setRotationY(m_rotY);

            m_ultimaPos = mouseEvent->pos();

            return true;
        }


        if (event->type() == QEvent::MouseButtonRelease) {

            m_arrastando = false;

            return true;
        }
    }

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
    }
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
