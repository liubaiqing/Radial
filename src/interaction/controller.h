#pragma once
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QUuid>
#include <QVariantMap>
#include <functional>

namespace trace {
class Backend;

// Coordinates ownership only. Geometry and unfinished paths stay in the shared project.
class InteractionController final : public QObject {
    Q_OBJECT
signals:
    void userTookOver();
public:
    explicit InteractionController(Backend *backend);
    void attach(QObject *window,QObject *workspace);
    QObject *workspace() const { return m_workspace.data(); }
    QObject *window() const { return m_window.data(); }
    quint64 inputEpoch() const { return m_inputEpoch; }
    bool active() const;
    bool busy() const;
    QString owner() const;
    QVariantMap runExternal(bool writes,const std::function<QVariantMap()> &execute);
private:
    bool eventFilter(QObject *,QEvent *) override;
    Backend *m_backend;
    QPointer<QObject> m_window,m_workspace;
    QSet<QUuid> m_externalPaths;
    quint64 m_inputEpoch=0;
    bool m_external=false;
    bool m_aiEditing=false;
};
}
