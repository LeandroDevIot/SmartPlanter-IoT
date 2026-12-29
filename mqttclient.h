#ifndef MQTTCLIENT_H
#define MQTTCLIENT_H

#include <QObject>
#include <QByteArray>
#include <QMqttClient>
#include <QMqttTopicName>
#include <QTimer>

class MqttClient : public QObject
{
    Q_OBJECT
public:
    explicit MqttClient(QObject *parent = nullptr);

    void conectar();
    bool estaConectado() const;
    bool publicar(const QString &topico,
                  const QString &mensagem,
                  bool retido = false);

signals:
    void mensagemRecebida(QString topico, QString mensagem);
    void conectado();
    void desconectado();

private slots:
    void receberMensagem(const QByteArray &mensagem, const QMqttTopicName &topico);
    void tentarReconectar();

private:
    QMqttClient *m_cliente = nullptr;
    QTimer *m_timerReconexao = nullptr;
};

#endif // MQTTCLIENT_H
