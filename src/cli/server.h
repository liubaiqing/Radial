#pragma once

#include <QLocalServer>
#include <QObject>

class QQuickWindow;

namespace trace {

class Backend;

// 命名管道命令行服务：AI / 脚本与界面走同一套 command 分发
class CliServer : public QObject
{
    Q_OBJECT
public:
    explicit CliServer(Backend *backend, QObject *parent = nullptr);
    void setWindow(QQuickWindow *window) { m_window=window; }
    bool listen(const QString &name);
    QString errorString() const { return m_server.errorString(); }
    QString name() const { return m_server.serverName(); }

private:
    void handle(QLocalSocket *socket);

    QVariantMap dispatch(QVariantMap request);
    QQuickWindow *m_window=nullptr;
    Backend *m_backend;
    QLocalServer m_server;
};

} // namespace trace
