#include "geometry/array.h"
#include "core/document.h"
#include <cmath>
#include <algorithm>
#include <QPainterPathStroker>

namespace trace {
QString arrayTransforms(const Document &doc,const QVariantMap &request,QVector<QTransform> &transforms)
{
    transforms.clear();
    if(doc.selection.isEmpty()) return QStringLiteral("请先选择图形");
    for(const auto &item:doc.items)
        if(item.selected && !doc.isEditable(item)) return QStringLiteral("选区含锁定或隐藏图形");
    const auto mode=request.value("mode").toString();
    if(mode!="linear" && mode!="radial") return QStringLiteral("请选择线性或环形阵列");
    bool valid=true;
    auto number=[&](const QString &key,double fallback=0.) {
        const auto field=request.value(key,fallback);
        bool ok=false;
        const double v=field.toDouble(&ok);
        if(!ok || field.typeId()==QMetaType::Bool || !std::isfinite(v) || std::abs(v)>1e9)
            valid=false;
        return v;
    };
    const double amount=number("count",2);
    const QPointF step(number("dx"),number("dy")),center(number("cx"),number("cy"));
    const auto degrees=std::remainder(number("degrees"),360.);
    if(!valid || amount<1 || amount>256 || std::trunc(amount)!=amount)
        return QStringLiteral("坐标或角度无效，数量须为 1 至 256 的整数");
    const int count=int(amount);
    if(doc.selection.size()*(count-1)>10000) return QStringLiteral("一次最多新增 10000 个图形");
    if(mode=="linear" ? step.isNull() : qFuzzyIsNull(degrees))
        return QStringLiteral("请指定有效的位移或旋转角度");
    for(int i=1;i<=qMax(1,count-1);++i) {
        QTransform transform;
        if(mode=="linear") transform.translate(step.x()*i,step.y()*i);
        else transform.translate(center.x(),center.y()).rotate(-degrees*i).translate(-center.x(),-center.y());
        transforms.append(transform);
    }
    return {};
}

// Every step is rigid. For copies i and j we only need to test the
// original against step j-i. Ignore overlap internal to one selection.
bool arrayOverlaps(const Document &doc,const QVector<QTransform> &steps)
{
    struct Footprint { QPainterPath area; QRectF bounds; };
    QVector<Footprint> originals;
    QRectF extent;
    for (const auto &item:doc.items) {
        if (!item.selected || item.objectOpacity<=0) continue;
        auto path=item.scenePath();
        QPainterPath area;
        if (item.kind==Kind::Text || item.kind==Kind::Formula || item.kind==Kind::Symbol) {
            area.addRect(item.localBounds());
            area=item.localToScene().map(area);
        } else {
            if (item.isFilled()) area=path;
            if (item.width>0 && item.lineStyle.value("pattern").toString()!="none") {
                QPainterPathStroker pen;
                pen.setWidth(item.width);
                pen.setCapStyle(Qt::FlatCap);
                auto outline=pen.createStroke(path);
                area=area.isEmpty()?outline:area.united(outline);
            }
        }
        if (!item.clip.isEmpty()) {
            QPainterPath clip;
            clip.addPolygon(item.localToScene().map(QPolygonF(item.clip)));
            area=area.intersected(clip);
        }
        if (area.isEmpty()) continue;
        const auto box=area.boundingRect();
        extent=extent.united(box);
        originals.append(Footprint{area,box});
    }
    std::sort(originals.begin(),originals.end(),[](const auto &a,const auto &b){
        return a.bounds.left()<b.bounds.left();
    });
    QVector<double> right;
    for (const auto &a:originals)
        right.append(right.isEmpty()?a.bounds.right():qMax(right.last(),a.bounds.right()));
    for (const auto &step:steps) {
        if (!extent.intersects(step.mapRect(extent))) continue;
        for (const auto &source:originals) {
            const auto box=step.mapRect(source.bounds);
            auto i=std::upper_bound(right.cbegin(),right.cend(),box.left())-right.cbegin();
            QPainterPath moved;
            for (;i<originals.size() && originals[i].bounds.left()<box.right();++i) {
                const auto &candidate=originals[i];
                if (!candidate.bounds.intersects(box)) continue;
                if (moved.isEmpty()) moved=step.map(source.area);
                if (!moved.intersects(candidate.area)) continue;
                const auto common=moved.intersected(candidate.area).boundingRect();
                if (common.width()>1e-7 && common.height()>1e-7) return true;
            }
        }
    }
    return false;
}

QString arraySelection(Document &doc,const QVariantMap &request,bool *overlap)
{
    QVector<QTransform> transforms;
    const auto error=arrayTransforms(doc,request,transforms);
    if(!error.isEmpty()) return error;
    if (overlap) *overlap=false;
    if(request.value("count",2).toDouble()==1) {
        for(auto *item:doc.selectedItems()) item->transformInScene(transforms.first());
        return {};
    }
    if (overlap) *overlap=arrayOverlaps(doc,transforms);
    // Always copy the initial selection, avoiding chained transforms and nested copies.
    const Document source=doc;
    QStringList created;
    for(const auto &transform:std::as_const(transforms)) {
        const auto ids=doc.copySelectedFrom(source,{});
        for(const auto &id:ids) doc.find(id)->transformInScene(transform);
        created.append(ids);
    }
    doc.setSelection(created);
    return {};
}
}
