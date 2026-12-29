#include "mqttclient.h"
#include <QDebug>

MqttClient::MqttClient(QObject *parent)
    : QObject{parent}
{
    m_cliente = new QMqttClient(this);
    m_cliente->setHostname("10.42.0.1");
    m_cliente->setPort(1883);
    m_cliente->setKeepAlive(30);

    m_timerReconexao = new QTimer(this);
    m_timerReconexao->setInterval(5000);
    connect(m_timerReconexao, &QTimer::timeout,
            this, &MqttClient::tentarReconectar);

    connect(m_cliente, &QMqttClient::connected, this, [this]() {
        m_timerReconexao->stop();

        m_cliente->subscribe(QMqttTopicFilter("smartplanter/+"));
        qDebug() << "MQTT conectado e inscrito nos tópicos smartplanter/+";

        emit conectado();
    });

    connect(m_cliente, &QMqttClient::disconnected, this, [this]() {
        qDebug() << "MQTT desconectado. Reconexão automática agendada.";
        if (!m_timerReconexao->isActive()) {
            m_timerReconexao->start();
        }
        emit desconectado();
    });

    connect(m_cliente, &QMqttClient::messageReceived,
            this, &MqttClient::receberMensagem);

    connect(m_cliente, &QMqttClient::stateChanged,
            this, [](QMqttClient::ClientState estado) {
                qDebug() << "Estado MQTT:" << estado;
            });

    connect(m_cliente, &QMqttClient::errorChanged,
            this, [this](QMqttClient::ClientError erro) {
                qDebug() << "Erro MQTT:" << erro;
                if (erro != QMqttClient::NoError && !m_timerReconexao->isActive()) {
                    m_timerReconexao->start();
                }
            });

    conectar();
}

void MqttClient::conectar()
{
    if (!m_cliente) {
        return;
    }

    if (m_cliente->state() == QMqttClient::Disconnected) {
        qDebug() << "Conectando ao broker MQTT"
                 << m_cliente->hostname() << ":" << m_cliente->port();
        m_cliente->connectToHost();
    }
}

bool MqttClient::estaConectado() const
{
    return m_cliente != nullptr
           && m_cliente->state() == QMqttClient::Connected;
}

void MqttClient::tentarReconectar()
{
    if (!m_cliente) {
        return;
    }

    if (m_cliente->state() == QMqttClient::Disconnected) {
        qDebug() << "Tentando reconectar ao broker MQTT...";
        m_cliente->connectToHost();
    } else if (m_cliente->state() == QMqttClient::Connected) {
        m_timerReconexao->stop();
    }
}

void MqttClient::receberMensagem(
    const QByteArray &mensagem,
    const QMqttTopicName &topico)
{
    const QString topicoTexto = topico.name();
    const QString mensagemTexto = QString::fromUtf8(mensagem).trimmed();

    qDebug() << "Topico:" << topicoTexto << "| Mensagem:" << mensagemTexto;
    emit mensagemRecebida(topicoTexto, mensagemTexto);
}

bool MqttClient::publicar(
    const QString &topico,
    const QString &mensagem,
    bool retido)
{
    if (!estaConectado()) {
        qDebug() << "MQTT desconectado. Publicação cancelada para:" << topico;
        return false;
    }

    const QMqttTopicName nomeTopico(topico);
    const qint32 id = m_cliente->publish(nomeTopico, mensagem.toUtf8(), 0, retido);

    if (id == -1) {
        qDebug() << "Falha ao publicar mensagem MQTT em:" << topico;
        return false;
    }

    qDebug() << "Mensagem publicada -> Tópico:" << topico
             << "| Mensagem:" << mensagem
             << "| Retido:" << retido;

    return true;
}