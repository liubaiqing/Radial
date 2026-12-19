#include "geometry/boolean.h"
#include "core/document.h"

namespace trace {
namespace {
// Preserve subpaths (including holes) and any cubic segments Qt did not flatten.
bool contour(const QPainterPath &path,Item &out)
{
    out.pos=path.boundingRect().center();
    int first=-1,last=-1;
    auto close=[&] {
        if (first>=0 && last!=first) out.edges.append(Edge{last,first});
    };
    for (int i=0;i<path.elementCount();++i) {
        const auto e=path.elementAt(i);
        QPointF p=QPointF(e)-out.pos;
        if (e.isMoveTo()) {
            close();
            first=last=out.nodes.size();
            out.nodes.append(p);
            continue;
        }
        Edge edge;
        edge.from=last;
        if (e.isCurveTo()) {
            edge.curved=true;
            edge.c1=p;
            edge.c2=QPointF(path.elementAt(++i))-out.pos;
            p=QPointF(path.elementAt(++i))-out.pos;
        }
        if (QLineF(out.nodes[first],p).length()<1e-8) edge.to=first;
        else { edge.to=out.nodes.size(); out.nodes.append(p); }
        if (edge.from!=edge.to || edge.curved) out.edges.append(edge);
        last=edge.to;
    }
    close();
    return !out.edges.isEmpty() && !path.boundingRect().isEmpty();
}
}

bool closedContour(const Item &shape)
{
    int start=-1,last=-1;
    for (const auto &e:shape.edges) {
        if (start<0) start=e.from;
        else if (last!=e.from) return false;
        last=e.to;
        if (last==start) start=-1;
    }
    if (start>=0) return false;
    return !shape.edges.isEmpty();
}

bool booleanCandidate(const Document &doc,const Item &item)
{
    return doc.isEditable(item) && item.group.isEmpty() && item.clip.isEmpty() &&
           item.kind!=Kind::Symbol && item.kind!=Kind::Text && item.kind!=Kind::Formula;
}

QString booleanSelection(Document &doc,const QString &mode)
{
    if (!QStringList{"union","subtract","intersect","xor","divide"}.contains(mode))
        return "未知布尔运算";
    QVector<QPainterPath> paths;
    QVector<QString> ids;
    for (const auto &item:doc.items) {
        if (!item.selected) continue;
        if (!booleanCandidate(doc,item))
            return "请先选择未编组的可编辑闭合轮廓";
        auto shape=item;
        if (!shape.ensureEdges()) return "无法读取轮廓";
        if (!closedContour(shape)) return "请先闭合所有路径";
        paths.append(shape.scenePath());
        ids.append(item.id);
    }
    if (paths.size()<2 || (mode=="divide" && paths.size()!=2))
        return mode=="divide" ? "分割需要两个闭合图形" : "请至少选择两个闭合图形";
    auto result=paths.first();
    QVector<QPainterPath> pieces;
    if (mode=="divide") {
        const auto overlap=result.intersected(paths.last());
        if (overlap.isEmpty()) return "两个图形没有重叠区域";
        pieces={result.subtracted(paths.last()),paths.last().subtracted(result),overlap};
    } else {
        for (int i=1;i<paths.size();++i) {
            const auto &p=paths[i];
            if (mode=="union") result=result.united(p);
            else if (mode=="subtract") result=result.subtracted(p);
            else if (mode=="intersect") result=result.intersected(p);
            else result=result.subtracted(p).united(p.subtracted(result));
        }
        pieces.append(result);
    }
    const auto &base=*doc.find(ids.first());
    QVector<Item> outputs;
    for (const auto &part:pieces) {
        Item out;
        out.name="组合路径";
        out.stroke=base.stroke;
        out.width=base.width;
        out.fill=base.fill;
        out.objectOpacity=base.objectOpacity;
        out.lineStyle=base.lineStyle;
        out.geometryEdited=true;
        if (contour(part,out)) outputs.append(out);
    }
    if (outputs.isEmpty() || (mode=="divide" && outputs.size()<2)) return "没有可生成的新区域";
    outputs.first().id=ids.first();
    *doc.find(ids.first())=outputs.first();
    for (int i=1;i<ids.size();++i) doc.remove(ids[i]);
    QVector<QString> selected{ids.first()};
    for (int i=1;i<outputs.size();++i) selected.append(doc.add(outputs[i]).id);
    doc.setSelection(selected);
    return {};
}
}
