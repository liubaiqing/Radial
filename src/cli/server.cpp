#include "cli/server.h"
#include "commands/registry.h"

#include <QDebug>
#include <QQuickWindow>
#include <QQuickItem>
#include <QKeySequence>
#include <QCoreApplication>
#include <QFileInfo>
#include <QMouseEvent>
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

QVariantMap CliServer::dispatch(QVariantMap request)
{
    auto fail=[](QString message) { return QVariantMap{{"ok",false},{"error",message}}; };
    request=commands::normalize(request);
    const auto identity=m_backend->identity();
    for (const auto &key: {"sessionId","projectId","boardId","revision"}) {
        QString suffix=key;
        suffix[0]=suffix[0].toUpper();
        const auto expected="expected"+suffix;
        if (request.contains(expected) &&
            QJsonValue::fromVariant(request.take(expected))!=QJsonValue::fromVariant(identity[key]))
            return {{"ok",false},{"code","STATE_CONFLICT"},{"error","工作区状态已发生变化"}};
    }
    const auto op=request["op"].toString();
    const auto action=request.value("action").toString();
    if (!m_window) return fail("工作区还未就绪");
    if (op=="snapshot") {
        const auto path=request["path"].toString();
        if (QFileInfo(path).suffix().toLower()!="png") return fail("截图需要 PNG 路径");
        const auto frame=m_window->grabWindow();
        if (frame.isNull() || !frame.save(path,"PNG")) return fail("截图保存失败");
        return {{"ok",true},{"path",path},{"pixelRatio",frame.devicePixelRatio()},
                {"width",frame.width()},{"height",frame.height()}};
    }
    if (op=="ui") {
        if (action=="inspect") {
            QVariantList controls;
            auto walk=[&](auto &&self,QQuickItem *item)->void {
                if (!item->isVisible()) return;
                if (!item->objectName().isEmpty()) {
                    const auto center=item->mapToScene(item->boundingRect().center());
                    controls.append(QVariantMap{{"name",item->objectName()},{"x",center.x()},{"y",center.y()},
                                                {"enabled",item->isEnabled()}});
                }
                for (auto *child:item->childItems()) self(self,child);
            };
            walk(walk,m_window->contentItem());
            return {{"ok",true},{"controls",controls},{"width",m_window->width()},{"height",m_window->height()}};
        }
        if (action=="text") {
            auto *focus=m_window->activeFocusItem();
            if (!focus || !focus->property("cursorPosition").isValid() || focus->property("readOnly").toBool() ||
                request["text"].typeId()!=QMetaType::QString) return fail("需要聚焦可编辑文本框");
            QInputMethodEvent text;
            text.setCommitString(request["text"].toString());
            QCoreApplication::sendEvent(focus,&text);
            return {{"ok",text.isAccepted()}};
        }
        if (action=="key") {
            const auto seq=QKeySequence::fromString(request["key"].toString(),QKeySequence::PortableText);
            if (seq.count()!=1 || seq[0].key()==Qt::Key_unknown) return fail("需要一个有效快捷键");
            for (const auto type:{QEvent::KeyPress,QEvent::KeyRelease}) {
                QKeyEvent event(type,seq[0].key(),seq[0].keyboardModifiers());
                QCoreApplication::sendEvent(m_window,&event);
            }
            return {{"ok",true}};
        }
        if (!QStringList{"click","double","drag","hover"}.contains(action)) return fail("未知窗口动作");
        const auto buttonName=request.value("button","left").toString();
        if (!QStringList{"left","right","middle"}.contains(buttonName)) return fail("鼠标按键无效");
        const auto button=buttonName=="right"?Qt::RightButton:buttonName=="middle"?Qt::MiddleButton:Qt::LeftButton;
        Qt::KeyboardModifiers mods;
        if (request["shift"].toBool()) mods|=Qt::ShiftModifier;
        if (request["ctrl"].toBool()) mods|=Qt::ControlModifier;
        if (request["alt"].toBool()) mods|=Qt::AltModifier;
        auto coordinate=[&](QString name,double limit) {
            bool ok=false;
            const auto v=request[name].toDouble(&ok);
            return ok && v>=0 && v<limit ? v : -1.;
        };
        const QPointF a(coordinate("x",m_window->width()),coordinate("y",m_window->height()));
        const QPointF b=action=="drag" ? QPointF(coordinate("x2",m_window->width()),coordinate("y2",m_window->height())) : a;
        if (a.x()<0 || a.y()<0 || b.x()<0 || b.y()<0) return fail("需要窗口内的逻辑像素坐标");
        auto send=[&](QEvent::Type type,QPointF p) {
            QMouseEvent event(type,p,p,m_window->mapToGlobal(p.toPoint()),type==QEvent::MouseMove?Qt::NoButton:button,
                              type==QEvent::MouseButtonRelease || action=="hover"?Qt::NoButton:button,mods);
            QCoreApplication::sendEvent(m_window,&event);
        };
        if (action=="hover") send(QEvent::MouseMove,a);
        else {
            send(QEvent::MouseButtonPress,a);
            if (action=="double") {
                send(QEvent::MouseButtonRelease,a);
                send(QEvent::MouseButtonPress,a);
                send(QEvent::MouseButtonDblClick,a);
            }
            if (action=="drag") send(QEvent::MouseMove,b);
            send(QEvent::MouseButtonRelease,b);
        }
        return {{"ok",true}};
    }
    if (QStringList{"view","settings","shortcuts","tool","ring"}.contains(op)) {
        if (op=="shortcuts" && action=="set") {
            const auto seq=QKeySequence::fromString(request["key"].toString(),QKeySequence::PortableText);
            if (seq.count()!=1 || seq[0].key()==Qt::Key_unknown) return fail("快捷键无效");
            request["code"]=int(seq[0].key());
            request["modifiers"]=int(seq[0].keyboardModifiers());
        }
        QVariant result;
        auto *workspace=m_window->property("commandWorkspace").value<QObject*>();
        if (!workspace || !QMetaObject::invokeMethod(workspace,"dispatch",Q_RETURN_ARG(QVariant,result),
                                      Q_ARG(QVariant,QVariant(request))) || !result.toMap().contains("ok"))
            return fail("工作区操作失败");
        return result.toMap();
    }
    return m_backend->command(request);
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
            result = dispatch(document.object().toVariantMap());
        } else {
            result = QVariantMap{{QStringLiteral("ok"), false},
                                 {QStringLiteral("error"), QStringLiteral("命令不是合法 JSON：%1").arg(error.errorString())}};
        }
        result.insert(m_backend->identity());
        const QJsonDocument reply(QJsonObject::fromVariantMap(result));
        socket->write(reply.toJson(QJsonDocument::Compact) + '\n');
        socket->flush();
    }
    if (socket->bytesAvailable() >= 16 * 1024 * 1024)
        socket->abort();
}

} // namespace trace
