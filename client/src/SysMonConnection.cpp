#include "SysMonConnection.hpp"

#include "protocol.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtEndian>

SysMonConnection::SysMonConnection(QObject *parent)
    : QObject(parent)
{
    connect(&socket_, &QTcpSocket::connected, this, &SysMonConnection::connected);
    connect(&socket_, &QTcpSocket::disconnected, this, &SysMonConnection::disconnected);
    connect(&socket_, &QTcpSocket::readyRead, this, &SysMonConnection::onReadyRead);
    connect(&socket_, &QTcpSocket::errorOccurred, this, &SysMonConnection::onSocketError);
}

void SysMonConnection::connectToHost(const QString &host, quint16 port)
{
    buffer_.clear();
    socket_.connectToHost(host, port);
}

void SysMonConnection::disconnect()
{
    socket_.disconnectFromHost();
}

bool SysMonConnection::isConnected() const
{
    return socket_.state() == QAbstractSocket::ConnectedState;
}

void SysMonConnection::sendJson_(const QJsonObject &obj)
{
    const QByteArray body = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    if (body.size() > 0x7fffffff) {
        emit errorOccurred(QStringLiteral("payload too large"));
        return;
    }
    const quint32 len = static_cast<quint32>(body.size());
    QByteArray frame(4 + body.size(), '\0');
    qToBigEndian(len, reinterpret_cast<uchar *>(frame.data()));
    std::memcpy(frame.data() + 4, body.constData(), static_cast<size_t>(body.size()));
    socket_.write(frame);
}

void SysMonConnection::sendHandshake()
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdHandshake);
    sendJson_(o);
}

void SysMonConnection::requestMetrics()
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdGetMetrics);
    sendJson_(o);
}

void SysMonConnection::subscribeMetrics(int intervalMs)
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdSubscribeMetrics);
    o[QString::fromUtf8(sysmon::protocol::kKeyIntervalMs)] = intervalMs;
    sendJson_(o);
}

void SysMonConnection::unsubscribeMetrics()
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdUnsubscribeMetrics);
    sendJson_(o);
}

void SysMonConnection::listProcesses()
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdListProcesses);
    sendJson_(o);
}

void SysMonConnection::killProcess(int pid, int signal)
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdKillProcess);
    o[QString::fromUtf8(sysmon::protocol::kKeyPid)] = pid;
    o[QString::fromUtf8(sysmon::protocol::kKeySignal)] = signal;
    sendJson_(o);
}

void SysMonConnection::tailLogs(const QString &source, const QString &path)
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdTailLogs);
    o[QString::fromUtf8(sysmon::protocol::kKeySource)] = source;
    o[QString::fromUtf8(sysmon::protocol::kKeyPath)] = path;
    sendJson_(o);
}

void SysMonConnection::stopTailLogs()
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdStopTailLogs);
    sendJson_(o);
}

void SysMonConnection::execShell(const QString &command)
{
    QJsonObject o;
    o[QString::fromUtf8(sysmon::protocol::kKeyCmd)] =
        QString::fromUtf8(sysmon::protocol::kCmdExecShell);
    o[QString::fromUtf8(sysmon::protocol::kKeyShellCommand)] = command;
    sendJson_(o);
}

void SysMonConnection::onReadyRead()
{
    appendIncoming_(socket_.readAll());
}

void SysMonConnection::onSocketError(QAbstractSocket::SocketError)
{
    emit errorOccurred(socket_.errorString());
}

void SysMonConnection::appendIncoming_(const QByteArray &chunk)
{
    buffer_.append(chunk);
    processFrames_();
}

void SysMonConnection::processFrames_()
{
    const QString typeKey = QString::fromUtf8(sysmon::protocol::kKeyType);
    while (buffer_.size() >= 4) {
        const quint32 len = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar *>(buffer_.constData()));
        if (len > 64u * 1024u * 1024u) {
            buffer_.clear();
            emit errorOccurred(QStringLiteral("frame too large"));
            return;
        }
        if (static_cast<qsizetype>(4 + len) > buffer_.size())
            break;
        const QByteArray body = buffer_.mid(4, static_cast<qsizetype>(len));
        buffer_.remove(0, 4 + static_cast<int>(len));

        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(body, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            emit errorOccurred(err.errorString());
            continue;
        }
        const QJsonObject obj = doc.object();
        const QString t = obj.value(typeKey).toString();

        if (t == QString::fromUtf8(sysmon::protocol::kTypeHandshake)) {
            emit handshakeReceived(obj);
        } else if (t == QString::fromUtf8(sysmon::protocol::kTypeMetrics)) {
            emit metricsReceived(obj.value(QStringLiteral("data")).toObject());
        } else if (t == QString::fromUtf8(sysmon::protocol::kTypeProcesses)) {
            emit processesReceived(obj.value(QStringLiteral("data")).toArray());
        } else if (t == QString::fromUtf8(sysmon::protocol::kTypeLogLine)) {
            emit logLineReceived(obj.value(QStringLiteral("line")).toString());
        } else if (t == QString::fromUtf8(sysmon::protocol::kTypeShellOutput)) {
            emit shellOutputReceived(obj.value(QStringLiteral("output")).toString());
        } else if (t == QString::fromUtf8(sysmon::protocol::kTypeOk)) {
            emit operationOk();
        } else if (t == QString::fromUtf8(sysmon::protocol::kTypeError)) {
            emit operationError(obj.value(QString::fromUtf8(sysmon::protocol::kKeyMessage)).toString());
        }
    }
}
