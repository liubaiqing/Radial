#include "core/pathedit.h"
#include "core/document.h"
#include <algorithm>
#include <cmath>

namespace trace {
namespace {
int indexFor(const QVariant &v,int size)
{
    if(v.typeId()!=QMetaType::Double && v.typeId()!=QMetaType::Int && v.typeId()!=QMetaType::LongLong) return -1;
    const double x=v.toDouble();
    return x>=0 && x<size && x==std::floor(x) ? int(x) : -1;
}
void swapMarkers(QJsonObject &style)
{
    for(const QString &suffix:QStringList{"","Length","Width"}) {
        const QString a="start"+suffix,b="end"+suffix;
        const auto old=style.value(a);
        style.insert(a,style.value(b));
        style.insert(b,old);
    }
}
void renumber(Item &a)
{
    const auto old=a.nodes;
    const auto modes=a.nodeModes;
    a.nodes.clear();
    a.nodeModes={};
    QHash<int,int> ids;
    auto remap=[&](int n){
        if(!ids.contains(n)) {
            ids.insert(n,a.nodes.size());
            a.nodeModes.insert(QString::number(a.nodes.size()),modes.value(QString::number(n)));
            a.nodes.append(old.at(n));
        }
        return ids.value(n);
    };
    for(auto &e:a.edges) {
        e.from=remap(e.from);
        e.to=remap(e.to);
    }
    a.points=QPolygonF(a.nodes);
}
QString split(Item &a,int i)
{
    Edge left=a.edges.at(i), right=left;
    const QPointF p=a.nodes.at(left.from), q=a.nodes.at(left.to);
    QPointF middle=(p+q)/2;
    if(left.curved) {
        if(left.form==CurveForm::Arc) return QStringLiteral("圆弧暂不支持插点");
        // de Casteljau subdivision at t=1/2 preserves the original curve.
        left.c1=(p+right.c1)/2;
        if(left.form==CurveForm::Quadratic) {
            right.c1=(right.c1+q)/2;
            middle=(left.c1+right.c1)/2;
        } else {
            const auto inner=(right.c1+right.c2)/2;
            right.c2=(right.c2+q)/2;
            left.c2=(left.c1+inner)/2;
            right.c1=(inner+right.c2)/2;
            middle=(left.c2+right.c1)/2;
        }
    }
    if(middle==p || middle==q) return QStringLiteral("无法插入重合节点");
    if(left.style.contains("end") || a.lineStyle.contains("end")) left.style["end"]="none";
    if(right.style.contains("start") || a.lineStyle.contains("start")) right.style["start"]="none";
    left.to=right.from=a.nodes.size();
    a.nodes.append(middle);
    a.edges[i]=left;
    a.edges.insert(i+1,right);
    return {};
}
QString eraseNode(Item &a,int n)
{
    const bool closed=a.edges.last().to==a.edges.first().from;
    if(a.nodes.size()<=(closed?3:2)) return QStringLiteral("请保留足够的路径节点");
    int prev=-1,next=-1;
    for(int i=0;i<a.edges.size();++i) {
        if(a.edges.at(i).from==n) next=i;
        if(a.edges.at(i).to==n) prev=i;
    }
    if(prev<0 || next<0) {
        a.edges.removeAt(qMax(prev,next));
    } else {
        auto &left=a.edges[prev];
        const auto right=a.edges.at(next);
        if(left.curved || right.curved || left.style!=right.style)
            return QStringLiteral("仅能合并样式相同的相邻直线");
        if(a.nodes.at(left.from)==a.nodes.at(right.to)) return QStringLiteral("删除后相邻节点将重合");
        left.to=right.to;
        a.edges.removeAt(next);
    }
    return {};
}
}
QString editPath(Document &doc,const QVariantMap &request)
{
    const auto id=request.value("id").toString();
    auto *src=doc.find(id);
    if(!src || id.isEmpty() || !doc.isEditable(*src) || !src->isLinework() ||
       !src->clip.isEmpty() || !src->startId.isEmpty() || !src->endId.isEmpty())
        return QStringLiteral("请选择可编辑的普通路径");
    Item a=*src;
    if(!a.ensureEdges() || a.edges.isEmpty()) return QStringLiteral("路径为空");
    QSet<int> seen;
    int expected=a.edges.first().from;
    for(auto &e:a.edges) {
        if(expected!=e.from || seen.contains(e.from) || e.from<0 || e.from>=a.nodes.size() ||
           e.to<0 || e.to>=a.nodes.size()) return QStringLiteral("路径不连续");
        seen.insert(e.from);
        expected=e.to;
        if(e.curved && e.form==CurveForm::Spline) {
            const auto p=a.nodes.at(e.from),q=a.nodes.at(e.to);
            e.c1=p+(q-a.nodes.at(qMax(0,e.from-1)))/6;
            e.c2=q-(a.nodes.at(qMin(int(a.nodes.size())-1,e.to+1))-p)/6;
            e.form=CurveForm::Cubic;
        }
    }
    if(seen.contains(expected) && expected!=a.edges.first().from) return QStringLiteral("不支持分支路径");
    seen.insert(expected);
    if(seen.size()!=a.nodes.size()) return QStringLiteral("存在孤立节点");
    const QString action=request.value("action").toString();
    if(action=="reverse") {
        std::reverse(a.edges.begin(),a.edges.end());
        swapMarkers(a.lineStyle);
        for(auto &e:a.edges) {
            std::swap(e.from,e.to);
            if(e.curved && e.form==CurveForm::Cubic) std::swap(e.c1,e.c2);
            swapMarkers(e.style);
        }
    } else if(action=="remove") {
        const int n=indexFor(request.value("node"),a.nodes.size());
        if(n<0) return QStringLiteral("节点索引无效");
        if(auto error=eraseNode(a,n);!error.isEmpty()) return error;
    } else {
        const int i=indexFor(request.value("edge"),a.edges.size());
        if(i<0) return QStringLiteral("边索引无效");
        if(action=="insert") {
            if(auto error=split(a,i);!error.isEmpty()) return error;
        } else if(action=="line" || action=="curve") {
            auto &e=a.edges[i];
            const auto p=a.nodes.at(e.from),q=a.nodes.at(e.to);
            if(p==q || e.curved==(action=="curve")) return QStringLiteral("无法转换该边");
            e.curved=!e.curved;
            e.form=CurveForm::Cubic;
            const QPointF offset(-(q-p).y()/6,(q-p).x()/6);
            e.c1=e.curved?p+(q-p)/3+offset:QPointF();
            e.c2=e.curved?q-(q-p)/3+offset:QPointF();
            a.nodeModes.remove(QString::number(e.from));
            a.nodeModes.remove(QString::number(e.to));
        } else return QStringLiteral("未知路径编辑操作");
    }
    renumber(a);
    a.kind=Kind::Path;
    a.geometryEdited=true;
    *src=a;
    doc.setSelection({id});
    return {};
}
}
