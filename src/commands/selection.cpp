#include <QScopedValueRollback>
#include <utility>
#include "qmlapi/backend.h"
#include <QJsonArray>
#include <QLineF>

namespace trace {
void Backend::selectCanvasTarget(const QString &id,bool toggle)
{
    const auto *target=std::as_const(m_project.m_document).find(id);
    if (!target) return;
    if (toggle) m_project.m_document.toggleSelection(id);
    else if (target->selected && m_project.m_document.separateCutFrames()) m_project.m_document.setSelection({id});
    else if (target->selected) return;
    else m_project.m_document.selectLayers({m_project.m_document.outerGroup(id)});
    QScopedValueRollback<bool> selection(m_selectionOnly,true);
    emit changed();
}

void Backend::selectCanvasItems(const QVector<QString> &ids)
{
    m_project.m_document.setSelection(ids);
    QScopedValueRollback<bool> selection(m_selectionOnly,true);
    emit changed();
}

QVariantMap Backend::selectionCommand(const QVariantMap &request)
{
    const auto invalid=[](QString error){ return QVariantMap{{"ok",false},{"error",error}}; };
    const QString op = request.value(QStringLiteral("op")).toString();

    const auto action=request.value("action","list").toString();
    const auto target=request.value("id").toString();
    const auto fields=request.value("fields").toMap();
    if (op=="selection.update") {
        if (fields.contains("frame")) {
            if (fields.size()!=1 || !m_project.m_document.applySelectionFrame(fields["frame"].toMap()))
                return invalid("请提供有效的多选位置或尺寸");
            return finishOk("已调整选区");
        }
        QVariantList edits;
        for (const auto &item : std::as_const(m_project.m_document.items)) {
            if (!item.selected) continue;
            auto edit=fields;
            edit["op"]="update";
            edit["id"]=item.id;
            edits.append(edit);
        }
        return execute({{"op","batch"},{"commands",edits}});
    }
    if (op=="selection") return {{"ok",true},{"selection",selectionInfo()},{"ids",m_project.m_document.selection.values()}};
    if (op=="part") {
        if (action=="clear") {clearPartSelection();return {{"ok",true}};}
        if (!target.isEmpty()) {
            const bool node=request.contains("node");
            const auto n=request.value(node?"node":"edge",0);
            bool valid=false;
            const int index=n.toInt(&valid);
            if (!valid || index<0 || n.toDouble()!=index || (node && request.contains("edge")) ||
                !selectPart(target,node?-1:index,node?index:-1)) return invalid("无效的边或节点");
        }
        if (request.contains("fields") && !editPart(fields)) return invalid("边或节点参数无效");
        auto part=partInfo();
        QVariantList coords;
        for (const auto &v:part["nodes"].toList()) {
            const auto p=v.toPointF();
            coords.append(QVariant(QVariantList{p.x(),p.y()}));
        }
        if (!part.contains("id")) return invalid("没有选中的边或节点");
        part["nodes"]=coords;
        return {{"ok",true},{"part",part}};
    }
    if (op == QLatin1String("select")) {
        m_partObjectId.clear();
        m_selectedEdge=m_selectedNode=-1;
        const QStringList ids = request.value(QStringLiteral("ids")).toStringList();
        if (request.value(QStringLiteral("clear")).toBool())
            m_project.m_document.clearSelection();
        if (!ids.isEmpty())
            m_project.m_document.setSelection(ids);
        else if (request.contains(QStringLiteral("id")))
            m_project.m_document.setSelection({request.value(QStringLiteral("id")).toString()});
        emit changed();
        return QVariantMap{{QStringLiteral("ok"), true}};
    }
    return invalid("未知操作");
}
} // namespace trace
