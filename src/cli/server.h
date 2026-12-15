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

// 命名管道命令行服务：AI / 脚本与界面走同一套 command 分发
class CliServer : public QObject
{
    Q_OBJECT
public:
    explicit CliServer(Backend *backend, QObject *parent = nullptr);
    void setWorkspace(QObject *controller) { m_workspace=controller; }
    void setWindow(QQuickWindow *window);
    bool listen(const QString &name);
    QString errorString() const { return m_server.errorString(); }
    QString name() const { return m_server.serverName(); }

private:
    bool eventFilter(QObject *,QEvent *) override;
    bool interacting() const;
    bool busy() const;
    quint64 m_inputEpoch=0;
    QSet<QUuid> m_userPaths;
    bool m_external=false;
    bool m_aiEditing=false;
    QVariantMap check(QVariantMap &request) const;
    void reply(QLocalSocket *socket,QVariantMap result);
    void advance(QLocalSocket *socket,std::shared_ptr<EditBatch> batch);
    void handle(QLocalSocket *socket);

    QVariantMap dispatch(QVariantMap request);
    QPointer<QObject> m_workspace;
    QQuickWindow *m_window=nullptr;
    Backend *m_backend;
    QLocalServer m_server;
};

} // namespace trace
