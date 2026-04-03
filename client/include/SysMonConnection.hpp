#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QTcpSocket>

class SysMonConnection : public QObject {
    Q_OBJECT
public:
    explicit SysMonConnection(QObject *parent = nullptr);

    void connectToHost(const QString &host, quint16 port);
    void disconnect();
    bool isConnected() const;

    void sendHandshake();
    void requestMetrics();
    void subscribeMetrics(int intervalMs);
    void unsubscribeMetrics();
    void listProcesses();
    void killProcess(int pid, int signal = 15);
    void tailLogs(const QString &source, const QString &path);
    void stopTailLogs();
    void execShell(const QString &command);

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &message);
    void handshakeReceived(const QJsonObject &obj);
    void metricsReceived(const QJsonObject &data);
    void processesReceived(const QJsonArray &arr);
    void logLineReceived(const QString &line);
    void shellOutputReceived(const QString &output);
    void operationOk();
    void operationError(const QString &message);

private slots:
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError);

private:
    void appendIncoming_(const QByteArray &chunk);
    void processFrames_();
    void sendJson_(const QJsonObject &obj);

    QTcpSocket socket_;
    QByteArray buffer_;
};
