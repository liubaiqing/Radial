#include "core/pathjoin.h"
#include "core/document.h"
#include <algorithm>

namespace trace {
namespace {
constexpr double epsilon=1e-6;
bool closed(const Item &a) {return a.edges.last().to==a.edges.first().from;}
bool endpoint(const Item &a,int n)
{
    return !closed(a) && (a.edges.first().from==n || a.edges.last().to==n);
}
bool chain(const Document &doc,const Item &item,Item &a)
{
    if(!item.isLinework() || !item.clip.isEmpty() || !doc.isEditable(item)
       || !item.startId.isEmpty() || !item.endId.isEmpty()) return false;
    a=item;
    if(!a.ensureEdges()) return false;
    QSet<int> seen;
    int next=a.edges.first().from;
    for(const auto &e:std::as_const(a.edges)) {
        if(e.from!=next || seen.contains(next) || next<0 || next>=a.nodes.size()) return false;
        seen.insert(next);
        next=e.to;
    }
    return next>=0 && next<a.nodes.size() && (closed(a) || !seen.contains(next));
}
bool markedEndpoint(const Item &item,int node)
{
    const bool start=item.edges.first().from==node;
    const auto &edge=start?item.edges.first():item.edges.last();
    const QString key=start?"start":"end";
    const auto value=edge.style.value(key).toString(item.lineStyle.value(key).toString());
    return !value.isEmpty() && value!="none";
}
bool compatible(const Item &a,const Item &b)
{
    if(a.group!=b.group || a.fill!=b.fill || !a.localToScene().isInvertible()) return false;
    // Circular arcs stay circular only under similarity transforms.
    if(std::any_of(b.edges.begin(),b.edges.end(),[](const Edge &e){return e.form==CurveForm::Arc;})) {
        const auto m=b.localToScene()*a.localToScene().inverted();
        const QPointF x(m.m11(),m.m12()),y(m.m21(),m.m22());
        if(!m.isInvertible() || !qFuzzyCompare(QPointF::dotProduct(x,x),QPointF::dotProduct(y,y)) ||
           qAbs(QPointF::dotProduct(x,y))>1e-10*QPointF::dotProduct(x,x)) return false;
    }
    return true;
}
QPointF scene(const Item &a,int node){return a.localToScene().map(a.nodes.at(node));}

// Preserve spline geometry before changing its neighbours. Keep arc and quadratic through-points.
void freezeSplines(Item &a)
{
    for(auto &e:a.edges) if(e.form==CurveForm::Spline) {
        const auto first=a.nodes.at(e.from),last=a.nodes.at(e.to);
        e.c1=first+(last-a.nodes.at(qMax(0,e.from-1)))/6;
        e.c2=last-(a.nodes.at(qMin(int(a.nodes.size())-1,e.to+1))-first)/6;
        e.form=CurveForm::Cubic;
    }
}
void append(Item &out,const Item &source,const QTransform &map,bool reverse)
{
    auto addNode=[&](int index) {
        const auto mode=source.nodeModes.value(QString::number(index));
        if(!mode.isUndefined()) out.nodeModes.insert(QString::number(out.nodes.size()),mode);
        out.nodes.append(map.map(source.nodes.at(index)));
    };
    if(out.nodes.isEmpty()) addNode(reverse?source.edges.last().to:source.edges.first().from);
    else out.nodeModes.remove(QString::number(out.nodes.size()-1));
    for(int i=0;i<source.edges.size();++i) {
        auto e=source.edges.at(reverse ? source.edges.size()-1-i : i);
        addNode(reverse?e.from:e.to);
        e.from=int(out.nodes.size())-2;
        e.to=e.from+1;
        if(e.curved) {
            e.c1=map.map(e.c1);
            e.c2=map.map(e.c2);
            if(reverse && e.form==CurveForm::Cubic) std::swap(e.c1,e.c2);
        }
        auto style=source.lineStyle;
        for(auto it=e.style.constBegin();it!=e.style.constEnd();++it) style.insert(it.key(),it.value());
        if(reverse) {
            for(QString suffix:QStringList{"","Length","Width"}) {
                const auto start="start"+suffix,end="end"+suffix;
                const auto old=style.value(start);
                style.insert(start,style.value(end));
                style.insert(end,old);
            }
        }
        if(!style.contains("stroke") && source.stroke!=out.stroke) style.insert("stroke",source.stroke.name(QColor::HexArgb));
        if(!style.contains("width") && source.width!=out.width) style.insert("width",source.width);
        for(auto it=out.lineStyle.constBegin();it!=out.lineStyle.constEnd();++it)
            if(style.value(it.key())==it.value()) style.remove(it.key());
        e.style=style;
        out.edges.append(e);
    }
}
void publish(Document &doc,Item &out)
{
    out.kind=Kind::Path;
    out.geometryEdited=true;
    out.points=QPolygonF(out.nodes);
    auto *target=doc.find(out.id);
    out.z=target->z;
    *target=out;
    doc.setSelection({out.id});
}
}
QVariantMap pathAction(const Document &doc,QString id,int node)
{
    Item a;
    const auto *src=doc.find(id);
    if(!src || node<0 || !chain(doc,*src,a) || node>=a.nodes.size()) return {};
    if(closed(a)) return {{"op","path.open"},{"id",id},{"node",node}};
    if(!endpoint(a,node) || markedEndpoint(a,node)) return {};
    QVariantMap candidate;
    const auto here=scene(a,node);
    for(auto it=doc.items.crbegin();it!=doc.items.crend();++it) {
        Item b;
        if(!chain(doc,*it,b) || closed(b) || !compatible(a,b)) continue;
        for(int n:{b.edges.first().from,b.edges.last().to}) {
            if(it->id==id && n==node) continue;
            if(QLineF(here,scene(b,n)).length()>epsilon || markedEndpoint(b,n)) continue;
            // Three-way junctions are alignment only. Never pick by layer order.
            if(!candidate.isEmpty()) return {};
            candidate={{"op","path.join"},{"id",id},{"node",node},{"otherId",b.id},{"otherNode",n}};
        }
    }
    return candidate;
}
QString joinPaths(Document &doc,QString id,int node,QString otherId,int otherNode)
{
    Item a,b;
    const auto *first=doc.find(id),*second=doc.find(otherId);
    if(!first || !second || !chain(doc,*first,a) || !chain(doc,*second,b)
        || !endpoint(a,node) || !endpoint(b,otherNode)) return QStringLiteral("请选择可编辑的开放路径端点");
    if(id!=otherId && (markedEndpoint(a,node) || markedEndpoint(b,otherNode)))
        return QStringLiteral("请先移除连接处的箭头");
    const bool touching=QLineF(scene(a,node),scene(b,otherNode)).length()<=epsilon;
    freezeSplines(a);
    auto out=a;
    out.nodes.clear();out.edges.clear();out.nodeModes={};
    if(id==otherId) {
        if(node==otherNode || (a.edges.size()==1 && !a.edges.first().curved))
            return QStringLiteral("无法闭合单条直线或同一端点");
        append(out,a,{},false);
        if(touching) {
            out.edges.last().to=0;
            out.nodes.removeLast();
            out.nodeModes.remove(QString::number(out.nodes.size()));
        } else {
            Edge closing;
            closing.from=int(out.nodes.size())-1;
            out.edges.append(closing);
        }
    } else {
        if(!touching || !compatible(a,b)) return QStringLiteral("需重合端点、相同分组与填充及兼容的圆弧变换");
        for(const auto &item:std::as_const(doc.items))
            if(item.startId==otherId || item.endId==otherId) return QStringLiteral("路径仍有关联对象");
        freezeSplines(b);
        const bool prepend=node==a.edges.first().from;
        const bool reverse=prepend==(otherNode==b.edges.first().from);
        const auto map=b.localToScene()*a.localToScene().inverted();
        // Only shared defaults belong on the resulting object.
        for(auto key:out.lineStyle.keys())
            if(b.lineStyle.value(key)!=out.lineStyle.value(key) ||
               (reverse && (key.startsWith("start") || key.startsWith("end"))))
                out.lineStyle.remove(key);
        if(prepend) append(out,b,map,reverse);
        append(out,a,{},false);
        if(!prepend) append(out,b,map,reverse);
        doc.remove(otherId);
    }
    publish(doc,out);
    return {};
}
QString openPath(Document &doc,QString id,int node)
{
    Item a;
    auto *src=doc.find(id);
    if(!src || !chain(doc,*src,a) || endpoint(a,node)) return QStringLiteral("请选择路径内部节点");
    freezeSplines(a);
    const auto start=std::find_if(a.edges.begin(),a.edges.end(),[node](const Edge &e){return e.from==node;});
    if(start==a.edges.end()) return QStringLiteral("节点无效");
    if (!closed(a)) {
        const auto index=start-a.edges.begin();
        auto fragment=[&](int first,int count) {
            Item source=a, out=a;
            source.edges=a.edges.mid(first,count);
            out.nodes.clear(); out.edges.clear(); out.nodeModes={};
            append(out,source,{},false);
            out.kind=Kind::Path;
            out.geometryEdited=true;
            out.points=QPolygonF(out.nodes);
            return out;
        };
        auto left=fragment(0,index);
        auto right=fragment(index,a.edges.size()-index);
        left.edges.last().style["end"]="none";
        right.edges.first().style["start"]="none";
        right.id.clear();
        *src=left;
        const auto second=doc.add(right).id;
        doc.setSelection({id,second});
        return {};
    }
    std::rotate(a.edges.begin(),start,a.edges.end());
    auto out=a;
    out.nodes.clear();out.edges.clear();out.nodeModes={};
    append(out,a,{},false);
    publish(doc,out);
    return {};
}
}
