#include "geometry/constraints.h"
#include "core/document.h"
#include <algorithm>
#include <cmath>

namespace trace {
namespace {
constexpr double eps=1e-8;
bool direction(const QString &mode)
{
    return mode=="parallel" || mode=="perpendicular" || mode=="collinear";
}

QLineF straight(const Item &item)
{
    if (!item.clip.isEmpty() || (item.kind!=Kind::Arrow && item.kind!=Kind::Path)) return {};
    const auto map=item.localToScene();
    if (item.edges.size()==1 && !item.edges.first().curved) {
        const auto &edge=item.edges.first();
        return map.map(QLineF(item.nodes.at(edge.from),item.nodes.at(edge.to)));
    }
    if (item.edges.isEmpty() && item.points.size()==2)
        return map.map(QLineF(item.points.first(),item.points.last()));
    return {};
}

double radius(const Item &item)
{
    if (item.kind!=Kind::Ellipse || !item.clip.isEmpty() || item.geometryEdited) return 0;
    const QPointF u=item.linear.map(QPointF(item.w/2,0));
    const QPointF v=item.linear.map(QPointF(0,item.h/2));
    const double r=QLineF({},u).length();
    if (qAbs(r-QLineF({},v).length())>eps*qMax(r,1.) ||
        qAbs(QPointF::dotProduct(u,v))>eps*r*r) return 0;
    return r;
}

bool follow(const Item &source,Item &target)
{
    const auto &rules=target.constraints;
    QPointF pivot,destination;
    double ratio=1,angle=0;
    if (rules.contains("equalRadius") || rules.contains("concentric")) {
        const double a=radius(source),b=radius(target);
        if (!(a>eps && b>eps)) return false;
        pivot=target.geometryCenter();
        destination=rules.contains("concentric") ? source.geometryCenter() : pivot;
        if (rules.contains("equalRadius")) ratio=a/b;
    } else {
        const auto a=straight(source),b=straight(target);
        if (!(a.length()>eps && b.length()>eps)) return false;
        pivot=destination=b.p1();
        if (rules.contains("equalLength")) ratio=a.length()/b.length();
        if (std::any_of(rules.begin(),rules.end(),direction)) {
            // Choose the closer of two opposite directions, preserving arrow orientation.
            angle=std::remainder(b.angle()-a.angle()+(rules.contains("perpendicular")?90.:0.),180.);
            if (rules.contains("collinear")) {
                const auto u=(a.p2()-a.p1())/a.length();
                destination=a.p1()+u*QPointF::dotProduct(pivot-a.p1(),u);
            }
        }
    }
    if (!qIsFinite(ratio) || !qIsFinite(angle)) return false;
    if (qAbs(angle)<1e-9 && qAbs(1-ratio)<1e-12 && QLineF(pivot,destination).length()<eps) return true;
    QTransform tx;
    tx.translate(destination.x(),destination.y());
    tx.rotate(angle);
    tx.scale(ratio,ratio);
    tx.translate(-pivot.x(),-pivot.y());
    if (!(target.linear*tx).isInvertible()) return false;
    target.transformInScene(tx);
    return true;
}
}

QStringList constraintOptions(const Document &doc)
{
    QStringList modes;
    if (doc.selection.size()==2) {
        auto it=doc.selection.cbegin();
        const auto *a=doc.find(*it++);
        const auto *b=doc.find(*it);
        if (a && b) {
            if (straight(*a).length()>eps && straight(*b).length()>eps)
                modes={"parallel","perpendicular","collinear","equalLength"};
            else if (radius(*a)>eps && radius(*b)>eps) modes={"equalRadius","concentric"};
        }
    }
    for (const auto &item:doc.items) if (item.selected && !item.constraintSource.isEmpty()) {
        modes.append("clear");
        break;
    }
    return modes;
}

QString setConstraint(Document &doc,const QString &mode)
{
    auto selected=doc.selectedItems();
    if (selected.isEmpty()) return QStringLiteral("请先选择图形");
    for (auto *item:selected)
        if (!doc.isEditable(*item)) return QStringLiteral("图形已隐藏或锁定");
    if (mode=="clear") {
        bool changed=false;
        for (auto *item:selected) {
            changed|=!item->constraints.isEmpty();
            item->clearConstraints();
        }
        return changed ? QString() : QStringLiteral("所选图形没有从动约束");
    }
    if (selected.size()!=2) return QStringLiteral("请选择两个图形");
    const bool circle=mode=="equalRadius" || mode=="concentric";
    if (!circle && !direction(mode) && mode!="equalLength") return QStringLiteral("未知几何约束");
    const auto &source=*selected.first();
    auto &target=*selected.last();
    if (source.id.isEmpty() || target.id.isEmpty() || source.id==target.id)
        return QStringLiteral("需要两个独立图形");
    QSet<QString> seen{target.id};
    for (auto *node=&source;node;node=node->constraintSource.isEmpty()?nullptr:doc.find(node->constraintSource)) {
        if (seen.contains(node->id)) return QStringLiteral("无法建立循环约束");
        seen.insert(node->id);
    }
    auto candidate=target;
    if (candidate.constraintSource!=source.id) candidate.clearConstraints();
    candidate.constraintSource=source.id;
    candidate.constraints.removeIf([&](const QString &other) {
        return (direction(mode) && direction(other)) || circle!=(other=="equalRadius" || other=="concentric");
    });
    if (!candidate.constraints.contains(mode)) candidate.constraints.append(mode);
    if (!follow(source,candidate))
        return circle ? QStringLiteral("请选择两个有效圆形") : QStringLiteral("请选择两条非零长度直线或箭头");
    target=candidate;
    applyConstraints(doc);
    return {};
}

void applyConstraints(Document &doc, bool preview)
{
    if (std::none_of(doc.items.cbegin(),doc.items.cend(),[](const Item &i){return !i.constraintSource.isEmpty();})) return;
    // Resolve dependency order independently of layer order, without recursive traversal.
    QHash<QString,int> byId;
    for (int i=0;i<doc.items.size();++i) byId.insert(doc.items.at(i).id,i);
    QVector<int> pending;
    QMultiHash<int,int> children;
    for (int i=0;i<doc.items.size();++i) {
        auto &item=doc.items[i];
        const int parent=byId.value(item.constraintSource,-1);
        if (item.constraintSource.isEmpty() || parent<0 || item.constraints.isEmpty()) {
            item.clearConstraints();
            pending.append(i);
        } else children.insert(parent,i);
    }
    while (!pending.isEmpty()) {
        const auto index=pending.takeLast();
        const auto &source=doc.items.at(index);
        const auto dependents=children.values(index);
        children.remove(index);
        for (int child:dependents) {
            auto &item=doc.items[child];
            if (doc.isEditable(item) && !follow(source,item) && !preview)
                item.clearConstraints();
            pending.append(child);
        }
    }
    // A malformed input file may contain a cycle. Never iterate it or move those items.
    for (int child:children) doc.items[child].clearConstraints();
}
}
