#pragma once

#include <QLocalServer>
#include <QObject>
#include <QPointer>
#include <memory>
#include <QUuid>
#include <QSet>

class QQuickWindow;

namespace trace {

class Backend;
class EditBatch;
class InteractionController;

// 命名管道命令行服务：AI / 脚本与界面走同一套 command 分发
class CliServer : public QObject
{
    Q_OBJECT
public:
    explicit CliServer(Backend *backend, InteractionController &interaction, QObject *parent = nullptr);
    bool listen(const QString &name);
    QString errorString() const { return m_server.errorString(); }
    QString name() const { return m_server.serverName(); }

private:
    QVariantMap check(QVariantMap &request) const;
    void reply(QLocalSocket *socket,QVariantMap result);
    void advance(QLocalSocket *socket,std::shared_ptr<EditBatch> batch);
    void handle(QLocalSocket *socket);

    QVariantMap dispatch(QVariantMap request);
    InteractionController &m_interaction;
    Backend *m_backend;
    QLocalServer m_server;
};

} // namespace trace
