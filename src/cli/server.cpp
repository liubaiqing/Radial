#include "cli/server.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

#include "qmlapi/backend.h"

namespace trace {

CliServer::CliServer(Backend *backend, QObject *parent)
    : QObject(parent)
    , m_backend(backend)
{
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server.nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            socket->setReadBufferSize(16 * 1024 * 1024);
            connect(socket, &QLocalSocket::readyRead, this, [this, socket] { handle(socket); });
            handle(socket);
        }
    });
}

bool CliServer::listen(const QString &name)
{
    m_server.removeServer(name);
    return m_server.listen(name);
}

void CliServer::handle(QLocalSocket *socket)
{
    while (socket->canReadLine()) {
        const QByteArray line = socket->readLine().trimmed();
        if (line.isEmpty())
            continue;
        QJsonParseError error{};
        const QJsonDocument document = QJsonDocument::fromJson(line, &error);
        QVariantMap result;
        if (document.isObject()) {
            result = m_backend->command(document.object().toVariantMap());
        } else {
            result = QVariantMap{{QStringLiteral("ok"), false},
                                 {QStringLiteral("error"), QStringLiteral("命令不是合法 JSON：%1").arg(error.errorString())}};
        }
        const QJsonDocument reply(QJsonObject::fromVariantMap(result));
        socket->write(reply.toJson(QJsonDocument::Compact) + '\n');
        socket->flush();
    }
    if (socket->bytesAvailable() >= 16 * 1024 * 1024)
        socket->abort();
}

} // namespace trace
