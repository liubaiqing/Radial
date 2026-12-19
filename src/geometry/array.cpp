#include "geometry/array.h"
#include "core/document.h"
#include <cmath>
#include <algorithm>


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

QString arraySelection(Document &doc,const QVariantMap &request,bool *overlap,OverlapCheck check)
{
    QVector<QTransform> transforms;
    const auto error=arrayTransforms(doc,request,transforms);
    if(!error.isEmpty()) return error;
    if (overlap) *overlap=false;
    if(request.value("count",2).toDouble()==1) {
        for(auto *item:doc.selectedItems()) item->transformInScene(transforms.first());
        return {};
    }
    if (overlap && check) *overlap=check(doc,transforms);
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
