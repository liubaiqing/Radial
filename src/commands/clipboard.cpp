#include "qmlapi/backend.h"
#include "branding.h"
#include <QJsonArray>
#include <QLineF>

namespace trace {
QVariantMap Backend::clipboardCommand(const QVariantMap &request)
{
    const auto invalid=[](QString error){ return QVariantMap{{"ok",false},{"error",error}}; };
    const QString op = request.value(QStringLiteral("op")).toString();

    const auto action=request.value("action","list").toString();
    const auto target=request.value("id").toString();
    const auto fields=request.value("fields").toMap();
    if (op == "clipCopy" || op == "clipCut") {
        if (!hasSelection()) return {{"ok",false}};
        m_clipboard=Document{};
        m_clipboard.copySelectedFrom(m_project.m_document,{});
        if (op == "clipCut")
            for (const auto &id:m_project.m_document.selection.values()) m_project.m_document.remove(id);
        return finishOk(QStringLiteral("已放入 %1 剪贴板").arg(brand::product));
    }
    if (op == "copy" || op == "clipPaste") {
        const double dx = request.value(QStringLiteral("dx"), 16).toDouble();
        const double dy = request.value(QStringLiteral("dy"), 16).toDouble();
        const auto ids=m_project.m_document.copySelectedFrom(op=="copy"?m_project.m_document:m_clipboard,{dx,dy});
        if (ids.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有选中对象")}};
        return finishOk(QStringLiteral("已复制 %1 个图形").arg(ids.size()));
    }
    return invalid("未知操作");
}
} // namespace trace
