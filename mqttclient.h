#ifndef MQTTCLIENT_H
#define MQTTCLIENT_H

#include <QObject>
#include <QByteArray>
#include <QMqttClient>
#include <QMqttTopicName>

class MqttClient : public QObject
{
    Q_OBJECT
public:
    explicit MqttClient(QObject *parent = nullptr);

    void conectar();
    bool publicar(const QString &topico, const QString &mensagem);

signals:
    void mensagemRecebida(QString topico, QString mensagem);

private slots:
    void receberMensagem(const QByteArray &mensagem, const QMqttTopicName &topico);

private:
    QMqttClient *m_cliente;

};

#endif // MQTTCLIENT_H
