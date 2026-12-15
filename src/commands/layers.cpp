#include "qmlapi/backend.h"
#include <QJsonArray>
#include <QLineF>

namespace trace {
QVariantMap Backend::layersCommand(const QVariantMap &request)
{
    const auto invalid=[](QString error){ return QVariantMap{{"ok",false},{"error",error}}; };
    const QString op = request.value(QStringLiteral("op")).toString();

    const auto action=request.value("action","list").toString();
    const auto target=request.value("id").toString();
    const auto fields=request.value("fields").toMap();
    if (op=="layers") {
        auto ids=request["ids"].toStringList();
        if (ids.isEmpty() && !target.isEmpty()) ids.append(target);
        for (const auto &id:ids) if (!m_project.m_document.hasLayer(id)) return invalid("未知图层："+id);
        bool ok=action=="list";
        if (action=="select" && !ids.isEmpty()) { selectLayers(ids); ok=true; }
        if (action=="rename" && !target.isEmpty()) ok=renameLayer(target,request["name"].toString());
        if (action=="move" && !target.isEmpty()) ok=moveLayer(target,request["target"].toString(),request["placement"].toString());
        if (action=="delete" && !ids.isEmpty()) ok=deleteLayers(ids);
        if (action=="flag" && request["value"].typeId()==QMetaType::Bool &&
            (!target.isEmpty() || (request["all"].typeId()==QMetaType::Bool && request["all"].toBool()))) {
            const auto flag=request["flag"].toString();
            if (!QStringList{"expanded","hidden","locked"}.contains(flag)) return invalid("未知图层标记");
            ok=setLayerFlag(target,flag,request["value"].toBool());
            if (!ok) {
                for (const auto &row:layerList()) {
                    const auto layer=row.toMap();
                    if (!target.isEmpty() && target!=layer["id"].toString()) continue;
                    if (flag=="expanded" && !layer["group"].toBool()) continue;
                    ok=layer[flag].toBool()==request["value"].toBool();
                    if (!ok) break;
                }
            }
        }
        if (!ok) return invalid("图层操作失败，请检查参数和层级");
        return {{"ok",true},{"layers",layerList()}};
    }
    if (op == QLatin1String("layer")) {
        const QString mode = request.value(QStringLiteral("mode")).toString();
        QStringList ids = request.value(QStringLiteral("ids")).toStringList();
        if (mode == QLatin1String("front"))
            m_project.m_document.moveToTop(ids);
        else if (mode == QLatin1String("back"))
            m_project.m_document.moveToBottom(ids);
        else if (mode == QLatin1String("up"))
            m_project.m_document.raise(ids);
        else if (mode=="down") m_project.m_document.lower(ids);
        else return invalid("未知层序");
        return finishOk(QStringLiteral("已调整叠放顺序"));
    }
    if (op == QLatin1String("group") || op == QLatin1String("ungroup")) {
        m_project.m_document.pushState();
        const QStringList ids = op == QLatin1String("group")
                                    ? m_project.m_document.groupSelected()
                                    : QStringList{m_project.m_document.ungroupSelected()};
        if (ids.isEmpty() || ids.first().isEmpty())
            return {{"ok",false},{"error",op=="group" ? QStringLiteral("请至少选择两个图层") : QStringLiteral("请选择一个组")}};
        QVariantMap reply = finishOk(op == QLatin1String("group")
                                         ? QStringLiteral("已编组 %1 个对象").arg(ids.size())
                                         : QStringLiteral("已取消编组"));
        reply[QStringLiteral("ids")] = ids;
        return reply;
    }
    return invalid("未知操作");
}
} // namespace trace
