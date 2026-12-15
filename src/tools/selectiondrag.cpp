#include "tools/selectiondrag.h"
#include <cmath>

namespace trace {
void SelectionDrag::apply(Document &document,QPointF delta,bool fromCenter,bool proportional) const
{
    if (originals.isEmpty()) return;
    if (!transforming()) {
        for (const auto &original : originals)
            if (auto *item=document.find(original.id)) item->pos=original.pos+delta;
        return;
    }
    QTransform transform;
    QRectF resizedBox;
    double constrainedScale=1;
    if (geometryHandle>=0) {
        const auto &item=originals.first();
        const auto vector=item.geometryHandles().at(geometryHandle)-transformCenter;
        const auto target=vector+delta;
        transform.translate(transformCenter.x(),transformCenter.y());
        if (item.kind==Kind::Ellipse && item.geometryHandles().size()==2) {
            const auto local=item.localToScene().inverted();
            const auto from=local.map(transformCenter+vector)-local.map(transformCenter);
            const auto to=local.map(transformCenter+target)-local.map(transformCenter);
            const bool horizontal=geometryHandle==0;
            const double factor=qBound(.01,horizontal ? to.x()/from.x() : to.y()/from.y(),100.);
            const auto axes=item.localToScene();
            const QTransform basis(axes.m11(),axes.m12(),axes.m21(),axes.m22(),0,0);
            transform=basis.inverted()*QTransform::fromScale(horizontal?factor:1,horizontal?1:factor)*basis*transform;
        } else {
            const double length=std::hypot(vector.x(),vector.y());
            const double factor=qBound(.01,std::hypot(target.x(),target.y())/length,100.);
            if (!item.isCircle() && !target.isNull())
                transform.rotateRadians(std::atan2(target.y(),target.x())-std::atan2(vector.y(),vector.x()));
            transform.scale(factor,factor);
        }
        transform=QTransform::fromTranslate(-transformCenter.x(),-transformCenter.y())*transform;
    } else {
        const bool centered=fromCenter;
        const bool shift=proportional;
        const auto anchor=centered ? transformCenter : shift ? box.topLeft()
                         : box.center()-QPointF(rx*box.width()/2,ry*box.height()/2);
        const auto handle=box.center()+QPointF(rx*box.width()/2,ry*box.height()/2);
        auto factor=[](double direction,double length,double delta,double fromPivot) {
            if (!direction) return 1.;
            return qBound(.01,1+direction*delta/qMax(1.,qAbs(fromPivot)>1e-6?qAbs(fromPivot):length),100.);
        };
        double sx=factor(rx,box.width(),delta.x(),centered?handle.x()-anchor.x():box.width());
        double sy=factor(ry,box.height(),delta.y(),centered?handle.y()-anchor.y():box.height());
        const bool uniform=locked || shift ||
                           (originals.size()==1 && originals.first().preservesProportions());
        if (uniform) {
            // Measure pointer motion along the handle's scaling direction.
            QPointF axis(rx ? handle.x()-anchor.x() : 0,
                         ry ? handle.y()-anchor.y() : 0);
            if (QPointF::dotProduct(axis,axis)<1e-12)
                axis=QPointF(rx*qMax(1.,box.width()),ry*qMax(1.,box.height()));
            const double change=QPointF::dotProduct(delta,axis)/QPointF::dotProduct(axis,axis);
            sx=sy=qBound(.01,1+change,100.);
        }
        transform.translate(anchor.x(),anchor.y());
        transform.scale(sx,sy);
        transform.translate(-anchor.x(),-anchor.y());
        if (originals.size()>1 && sx!=sy) {
            resizedBox=transform.mapRect(box);
            constrainedScale=qMin(sx,sy);
        }
    }
    for (const auto &original:originals) {
        if (auto *item=document.find(original.id)) {
            *item=original;
            if (resizedBox.isEmpty() || !original.preservesProportions()) {
                item->transformInScene(transform);
                continue;
            }
            const auto bounds=original.selectionBounds();
            // Keep the same alignment within the space available around the fitted shape.
            auto fitOffset=[](double offset,double space,double newSpace) {
                return space>1e-7 ? offset/space*newSpace : newSpace/2;
            };
            const QPointF offset(
                fitOffset(bounds.left()-box.left(),box.width()-bounds.width(),
                          resizedBox.width()-constrainedScale*bounds.width()),
                fitOffset(bounds.top()-box.top(),box.height()-bounds.height(),
                          resizedBox.height()-constrainedScale*bounds.height()));
            const auto target=resizedBox.topLeft()+offset;
            QTransform fitted;
            fitted.translate(target.x(),target.y());
            fitted.scale(constrainedScale,constrainedScale);
            fitted.translate(-bounds.left(),-bounds.top());
            item->transformInScene(fitted);
        }
    }
}

}
