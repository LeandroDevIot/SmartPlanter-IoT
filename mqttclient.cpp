#include "mqttclient.h"
#include <QDebug>

MqttClient::MqttClient(QObject *parent)
    : QObject{parent}
{

    m_cliente = new QMqttClient(this);

    m_cliente->setHostname("10.42.0.1");
    m_cliente->setPort(1883);

    connect(m_cliente, &QMqttClient::connected, this, [this](){

        m_cliente->subscribe(
            QMqttTopicFilter("smartplanter/+")
            );

        qDebug() << "Inscrito nos tópicos SmartPlanter";
    });

    connect(m_cliente, &QMqttClient::messageReceived,
            this, &MqttClient::receberMensagem);


    connect(m_cliente, &QMqttClient::stateChanged,
            this, [](QMqttClient::ClientState estado) {
                qDebug() << "Estado MQTT:" << estado;
            });

    connect(m_cliente, &QMqttClient::errorChanged,
            this, [](QMqttClient::ClientError erro) {
                qDebug() << "Erro MQTT:" << erro;
            });

    m_cliente->connectToHost();

}

void MqttClient::receberMensagem(
    const QByteArray &mensagem,
    const QMqttTopicName &topico)
{
    QString topicoTexto = topico.name();
    QString mensagemTexto = QString::fromUtf8(mensagem);

    qDebug() << "Topico:" << topicoTexto;
    qDebug() << "Mensagem:" << mensagemTexto;
    emit mensagemRecebida(topicoTexto, mensagemTexto);
}

bool MqttClient::publicar(
    const QString &topico,
    const QString &mensagem)
{
    if (m_cliente->state() != QMqttClient::Connected) {
        qDebug() << "MQTT desconectado. Publicação cancelada.";
        return false;
    }

    QMqttTopicName nomeTopico(topico);

    qint32 id = m_cliente->publish(
        nomeTopico,
        mensagem.toUtf8()
        );

    if (id == -1) {
        qDebug() << "Falha ao publicar mensagem MQTT.";
        return false;
    }

    qDebug() << "Mensagem publicada:";
    qDebug() << "Tópico:" << topico;
    qDebug() << "Mensagem:" << mensagem;

    return true;
}