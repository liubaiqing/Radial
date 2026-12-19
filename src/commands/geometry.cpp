#include "qmlapi/backend.h"
#include "core/pathjoin.h"
#include "core/pathedit.h"
#include "geometry/array.h"
#include "rendering/artwork.h"
#include "services/library.h"
#include "geometry/boolean.h"
#include <QJsonArray>
#include <QLineF>
#include <algorithm>

namespace trace {
QVariantMap Backend::geometryCommand(const QVariantMap &request)
{
    const auto invalid=[](QString error){ return QVariantMap{{"ok",false},{"error",error}}; };
    const QString op = request.value(QStringLiteral("op")).toString();

    const auto action=request.value("action","list").toString();
    const auto target=request.value("id").toString();
    const auto fields=request.value("fields").toMap();
    if (op=="library") {
        if (action=="delete" && (request.value("confirm").typeId()!=QMetaType::Bool || !request.value("confirm").toBool())) return invalid("删除本机元件需明确确认");
        auto reply=libraryCommand(m_project.m_document,request);
        if (reply.value("ok").toBool()) {
            if (action=="place") {
                m_partObjectId.clear();
                m_selectedEdge=m_selectedNode=-1;
                finishOk({});
            } else if (action!="list") emit libraryChanged();
        }
        return reply;
    }
    if (op=="path.join" || op=="path.open" || op=="boolean" || op=="array" || op=="path.edit") {
        auto &doc=m_project.m_document;
        QString error;
        bool overlap=false;
        if (op=="array") error=arraySelection(doc,request,&overlap,arrayOverlaps);
        else if (op=="path.edit") error=editPath(doc,request);
        else if (op=="boolean") error=booleanSelection(doc,request.value("mode").toString());
        else {
            auto index=[&](const QString &key) {
                const auto v=request.value(key);
                if (v.typeId()==QMetaType::Bool || v.typeId()==QMetaType::QString) return -1;
                bool ok=false;
                const double d=v.toDouble(&ok);
                return ok && d>=0 && d<=INT_MAX && d==int(d) ? int(d) : -1;
            };
            if (target.isEmpty() || index("node")<0) return invalid("请指定路径和有效节点");
            if (op=="path.open") error=openPath(doc,target,index("node"));
            else {
                const auto other=request.value("otherId").toString();
                if (other.isEmpty() || index("otherNode")<0) return invalid("请指定另一端点");
                error=joinPaths(doc,target,index("node"),other,index("otherNode"));
            }
        }
        if (!error.isEmpty()) return invalid(error);
        m_partObjectId.clear();
        m_selectedEdge=m_selectedNode=-1;
        auto result=finishOk(op=="array" ? "已应用变换" : op=="path.edit" ? "已修改路径" :
                             op=="boolean" ? "形状运算完成" : op=="path.open" ? "已断开路径" : "已连接路径");
        if (op=="array") result["overlap"]=overlap;
        result["ids"]=doc.selection.values();
        return result;
    }
    if (op=="stroke" || op=="rotate" || op=="transform") {
        if (!hasSelection()) return invalid("请先选择图形");
        if (op=="stroke") {
            if (!editObjectStroke(fields)) return invalid("描边参数无效");
        } else if (op=="rotate") {
            bool valid=false;
            const auto degrees=request["degrees"].toDouble(&valid);
            if (!valid || !qIsFinite(degrees)) return invalid("旋转角度无效");
            rotateSelection(degrees);
        } else {
            const auto values=request["matrix"].toList();
            if (values.size()!=6) return invalid("matrix 需要六个数");
            double v[6];
            for (int i=0;i<6;++i) {
                bool valid=false;
                v[i]=values[i].toDouble(&valid);
                if (!valid || !qIsFinite(v[i])) return invalid("无效的仿射系数");
            }
            const QTransform map(v[0],v[1],v[2],v[3],v[4],v[5]);
            if (!map.isInvertible()) return invalid("变换矩阵不可逆");
            for (auto &item:m_project.m_document.items) if (item.selected) item.transformInScene(map);
            finishOk({});
        }
        return {{"ok",true},{"selection",selectionInfo()}};
    }

    if (op == QLatin1String("align")) {
        const QString axis = request.value(QStringLiteral("axis"), QStringLiteral("left")).toString();
        const bool distributing=axis=="spaceX" || axis=="spaceY";
        const auto issue=m_project.m_document.alignmentIssue(distributing);
        // Legacy CLI single-item alignment uses the scene origin.
        if (!issue.isEmpty() && (distributing || selectedCount()>1)) return invalid(issue);
        if (distributing) {
            const bool x=axis=="spaceX";
            struct Slot { Item *item; double start,extent; };
            QVector<Slot> slotsToPlace;
            for (auto &item:m_project.m_document.items) if (item.selected) {
                const auto b=item.selectionBounds();
                slotsToPlace.append(Slot{&item,x?b.left():b.top(),x?b.width():b.height()});
            }
            std::stable_sort(slotsToPlace.begin(),slotsToPlace.end(),[](auto a,auto b){return a.start<b.start;});
            double freeSpace=slotsToPlace.last().start-slotsToPlace.first().start;
            for (int i=0;i<slotsToPlace.size()-1;++i) freeSpace-=slotsToPlace[i].extent;
            const double gap=freeSpace/(slotsToPlace.size()-1);
            double cursor=slotsToPlace.first().start;
            for (int i=1;i<slotsToPlace.size()-1;++i) {
                cursor+=slotsToPlace[i-1].extent+gap;
                auto &slot=slotsToPlace[i];
                (x?slot.item->pos.rx():slot.item->pos.ry())+=cursor-slot.start;
            }
            return finishOk("已按等间距排列");
        }
        if (!QStringList{"top","middle","bottom","right","center","left"}.contains(axis)) return invalid("未知对齐方式");
        const auto ref=request.value("reference",alignLast() && issue.isEmpty() &&
            !m_project.m_document.alignmentAnchor().isEmpty() ? "last":"selection").toString();
        if (ref!="last" && ref!="selection") return invalid("未知对齐基准");
        const auto &doc=m_project.m_document;
        const auto *anchor=ref=="last" ? doc.find(doc.alignmentAnchor()) : nullptr;
        if (ref=="last" && (!anchor || selectedCount()<2)) return invalid("请重新选择基准对象");
        const auto reference = anchor ? anchor->selectionBounds() :
                               selectedCount()>1 ? doc.selectionBounds() : QRectF{};
        for (Item &item : m_project.m_document.items) {
            if (!item.selected)
                continue;
            const QRectF bounds = item.selectionBounds();
            if (axis == "top")
                item.pos.ry() += reference.top() - bounds.top();
            else if (axis == "middle")
                item.pos.ry() += reference.center().y() - bounds.center().y();
            else if (axis == "bottom")
                item.pos.ry() += reference.bottom() - bounds.bottom();
            else if (axis == "right")
                item.pos.rx() += reference.right() - bounds.right();
            else if (axis == "center")
                item.pos.rx() += reference.center().x() - bounds.center().x();
            else
                item.pos.rx() += reference.left() - bounds.left();
        }
        return finishOk(QStringLiteral("已对齐"));
    }
    if (op == "nudge") {
        for (auto &item : m_project.m_document.items)
            if (item.selected) item.pos += QPointF(request.value("dx").toDouble(), request.value("dy").toDouble());
        return finishOk({});
    }
    if (op == QLatin1String("flip")) {
        const QRectF box = m_project.m_document.selectionBounds();
        const auto axis=request.value("axis","horizontal").toString();
        if (axis!="horizontal" && axis!="vertical") return invalid("未知翻转方向");
        const auto reflection=axis=="vertical" ? QTransform(1,0,0,-1,0,2*box.center().y())
                                               : QTransform(-1,0,0,1,2*box.center().x(),0);
        for (Item &item : m_project.m_document.items) {
            if (!item.selected)
                continue;
            item.transformInScene(reflection);
        }
        return finishOk(QStringLiteral("已翻转"));
    }
    if (op == QLatin1String("cut")) {
        for (const auto &key : {"x1","y1","x2","y2","gap"}) {
            if (QString::fromLatin1(key)=="gap" && !request.contains(key)) continue;
            const auto value=QJsonValue::fromVariant(request.value(key));
            if (!value.isDouble() || !qIsFinite(value.toDouble())) return invalid("切割坐标与间距必须是有效数字");
        }
        const QPointF a(request["x1"].toDouble(),request["y1"].toDouble());
        const QPointF b(request["x2"].toDouble(),request["y2"].toDouble());
        const double gap=request.value("gap",6.).toDouble();
        if (gap<0 || gap>1000) return invalid("切割间距须在 0–1000 px 之间");
        if (QLineF(a,b).length()<1e-6) return invalid("切割线太短");
        if (m_project.m_document.selection.isEmpty()) return invalid("请先选中要切割的图形");
        const auto bordered=QJsonValue::fromVariant(request.value("bordered",false));
        if (!bordered.isBool()) return invalid("bordered 必须是布尔值");
        const auto pieces=m_project.m_document.cutPreview(a,b,gap,bordered.toBool());
        if (pieces.isEmpty()) return invalid("切割线未穿过可切割的图形");
        const auto ids=m_project.m_document.applyCut(pieces);
        m_partObjectId.clear();
        m_selectedEdge=m_selectedNode=-1;
        auto reply=finishOk(QStringLiteral("已切割 %1 个图形，生成 %2 部分").arg(pieces.size()).arg(ids.size()));
        reply["ids"]=ids;
        reply["gap"]=gap;
        return reply;
    }

    return invalid("未知操作");
}
} // namespace trace
