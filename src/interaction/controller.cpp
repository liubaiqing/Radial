#include "interaction/controller.h"
#include "qmlapi/backend.h"
#include <QGuiApplication>
#include <QEvent>
#include <QScopedValueRollback>

namespace trace {
InteractionController::InteractionController(Backend *backend):m_backend(backend)
{
    connect(backend,&Backend::pathRecorded,this,[this](QUuid id,bool pending) {
        if (pending && m_external) m_externalPaths.insert(id);
        else m_externalPaths.remove(id);
    });
    connect(backend,&Backend::pathsResolved,this,[this]{m_externalPaths.clear();});
    connect(backend,&Backend::boardsChanged,this,[this] {
        QSet<QUuid> keep;
        for (int i=0;i<m_backend->boardCount();++i)
            if (m_backend->pendingOnBoard(i)) keep.insert(m_backend->boardKey(i));
        m_externalPaths.intersect(keep);
    });
}

void InteractionController::attach(QObject *window,QObject *workspace)
{
    m_window=window;
    m_workspace=workspace;
    QCoreApplication::instance()->installEventFilter(this);
}

bool InteractionController::eventFilter(QObject *watched,QEvent *event)
{
    if (!m_external && (watched==m_window || watched==QCoreApplication::instance())) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::TouchBegin:
        case QEvent::TabletPress:
        case QEvent::InputMethod:
        case QEvent::KeyPress:
        case QEvent::Wheel:
            if ((m_aiEditing || !m_externalPaths.isEmpty()) && owner()==QLatin1String("cli"))
                emit userTookOver();
            m_aiEditing=false;
            if (m_window && m_backend->pendingOnBoard(m_backend->activeBoard()))
                m_externalPaths.remove(m_backend->document().boardId);
            ++m_inputEpoch;
            break;
        default: break;
        }
    }
    return false;
}

bool InteractionController::active() const
{
    return m_backend->previewing() || m_backend->pendingOnBoard(m_backend->activeBoard()) ||
           (m_workspace && m_workspace->property("editingActive").toBool());
}

QString InteractionController::owner() const
{
    if (QGuiApplication::modalWindow()) return QStringLiteral("user");
    if (!active()) return QStringLiteral("none");
    const bool external=m_backend->pendingOnBoard(m_backend->activeBoard())
        ? m_externalPaths.contains(m_backend->document().boardId) : m_aiEditing;
    return external ? QStringLiteral("cli") : QStringLiteral("user");
}

bool InteractionController::busy() const
{
    return owner()==QLatin1String("user");
}

QVariantMap InteractionController::runExternal(bool writes,const std::function<QVariantMap()> &execute)
{
    if (!writes) return execute();
    const bool before=active();
    QScopedValueRollback<bool> external(m_external,true);
    auto result=execute();
    if (!active()) m_aiEditing=false;
    else if (!before && result.value("ok").toBool()) m_aiEditing=true;
    return result;
}
}
