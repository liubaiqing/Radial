#pragma once
#include <QVariantMap>
#include <QSet>

namespace trace::commands {
enum class Domain { Project, Layers, Selection, Clipboard, Geometry, Items, History, Query, Batch, Workspace, Window, Unknown };
struct Spec {
    Domain domain;
    QString parameters;
    QString effect;
    bool batch;
    QString condition;
};
const QMap<QString,Spec> &registry();
QVariantMap describe();
inline Spec lookup(const QString &op) {
    return registry().value(op,{Domain::Unknown,{}, {},false,{}});
}
inline QVariantMap normalize(QVariantMap request)
{
    static const QHash<QString,QString> names={
        {"selection.duplicate","copy"},{"clipboard.copy","clipCopy"},{"clipboard.cut","clipCut"},
        {"clipboard.paste","clipPaste"},{"selection.delete","remove"},{"selection.group","group"},
        {"selection.ungroup","ungroup"},{"project.new","new"},{"project.open","open"},
        {"project.save","save"},{"project.rename","renameProject"},{"geometry.rotate","rotate"},
        {"geometry.flip","flip"},{"geometry.align","align"},{"geometry.transform","transform"},
        {"board.create","artboard:add"},{"board.activate","artboard:switch"},{"board.delete","artboard:delete"},
        {"view.fitWindow","view:fit"},{"view.resetCenter","view:center"}
    };
    const auto op=request.value("op").toString();
    if (names.contains(op)) {
        const auto parts=names[op].split(':');
        request["op"]=parts.first();
        if (parts.size()>1) request["action"]=parts.last();
    } else if (op.startsWith("tool.")) {
        static const QHash<QString,QString> paths={{"curve.quadratic","curve"},{"curve.cubic","cubic"},
            {"curve.spline","spline"},{"curve.arc","arc"}};
        request["op"]="tool";
        request["action"]="set";
        request["name"]=paths.value(op.mid(5),op.mid(5));
    }
    return request;
}

inline bool readOnly(const QVariantMap &r)
{
    const auto op=r.value("op").toString();
    const auto action=r.value("action").toString();
    const auto spec=lookup(op);
    if (spec.effect=="query") return true;
    if (op=="part") return action!="clear" && !r.contains("fields") && !r.contains("id");
    if (op=="library") return action=="list";
    if (op=="ui") return action=="inspect";
    if (op=="project" || op=="artboard" || op=="layers")
        return !r.contains("action") || action=="list" || (op=="project" && action=="fileInfo");
    return QStringList{"settings","view","ring","shortcuts","tool"}.contains(op)
        && (action.isEmpty() || action=="get") && !r.contains("fields");
}
} // namespace trace::commands
