#include "qmlapi/boarditem.h"
#include "qmlapi/backend.h"
#include <QPainter>
#include <limits>

namespace trace {
namespace {
QRectF bounds(const Item &item)
{
    const auto path=item.clip.isEmpty() ? item.scenePath() : QPainterPath{};
    return path.isEmpty() ? item.selectionBounds() : path.boundingRect();
}

struct Match {
    double delta=0;
    QString label;
    QVector<QLineF> lines;
};
}

QPointF BoardItem::snap(QPointF point, Qt::KeyboardModifiers modifiers)
{
    m_snapHit.reset();
    m_guideLabels.clear();
    m_guideLines.clear();
    m_guidePosition=point;
    if (!m_backend || m_marquee || (!m_guides && !m_snap) ||
        (m_tool=="select" && !dragging())) return point;

    const bool objects=m_snap && m_points;
    const bool compare=m_guides || objects;
    const bool transforming=m_tool=="select" && !m_localDrag && !m_original.isEmpty();
    const bool rod=transforming && m_geometryHandle>=0;
    const bool resize=transforming && !rod && (m_rx || m_ry);
    const bool moving=transforming && !rod && !resize;
    const bool drawing=m_dragging && (m_tool=="rect" || m_tool=="ellipse");
    const auto tolerance=qBound(1,m_tolerance,24)*unitsPerPixel();
    if (!m_targetsReady) {
        m_targets.clear();
        m_anchors={{QPointF(),SnapKind::Center}};
        m_segments.clear();
        m_unitCircles.clear();
        const auto &doc=m_backend->document();
        if (compare) {
            for (const auto &item : doc.items) {
                if ((m_tool=="select" && item.selected) || !doc.isVisible(item)) continue;
                const auto box=bounds(item);
                m_targets.append(box);
                // Translation and box resize use axis projections only.
                if (moving || resize) continue;
                m_anchors.append({item.geometryCenter(),SnapKind::Center});
                const auto map=item.localToScene();
                for (const auto &p : item.nodes) m_anchors.append({map.map(p),SnapKind::End});
                if (item.nodes.isEmpty())
                    for (const auto &p : item.points) m_anchors.append({map.map(p),SnapKind::End});
                if (item.kind==Kind::Ellipse && !item.geometryEdited && item.clip.isEmpty() && item.w>0 && item.h>0) {
                    auto circle=map;
                    circle.translate(item.w/2,item.h/2);
                    circle.scale(item.w/2,item.h/2);
                    m_unitCircles.append(circle);
                }
                const auto path=item.scenePath();
                for (int i=0;i<path.elementCount();++i) {
                    const auto e=path.elementAt(i);
                    if (e.isMoveTo() || e.isLineTo()) m_anchors.append({QPointF(e.x,e.y),SnapKind::End});
                    if (i && e.isLineTo() && item.clip.isEmpty()) {
                        const QLineF segment(path.elementAt(i-1),e);
                        if (!segment.isNull()) {
                            m_segments.append(segment);
                            m_anchors.append({segment.center(),SnapKind::Middle});
                        }
                    }
                    if (e.isCurveTo()) {
                        i+=2;
                        const auto end=path.elementAt(i);
                        m_anchors.append({QPointF(end.x,end.y),SnapKind::End});
                    }
                }
            }
        }
        if (moving) {
            m_moveBounds=bounds(m_original.first());
            for (int i=1;i<m_original.size();++i) {
                const auto b=bounds(m_original[i]);
                m_moveBounds.setCoords(qMin(b.left(),m_moveBounds.left()),qMin(b.top(),m_moveBounds.top()),
                                       qMax(b.right(),m_moveBounds.right()),qMax(b.bottom(),m_moveBounds.bottom()));
            }
        }
        m_targetsReady=true;
    }
    QPointF delta=point-m_press;
    QPointF scaleAxis;
    if (resize && (m_locked || modifiers.testFlag(Qt::ShiftModifier) ||
                   (m_original.size()==1 && m_original.first().preservesProportions()))) {
        const auto handle=m_box.center()+QPointF(m_rx*m_box.width()/2,m_ry*m_box.height()/2);
        const auto pivot=modifiers.testFlag(Qt::ControlModifier) ? m_transformCenter
            : modifiers.testFlag(Qt::ShiftModifier) ? m_box.topLeft() : m_box.center()*2-handle;
        scaleAxis={m_rx ? handle.x()-pivot.x() : 0,m_ry ? handle.y()-pivot.y() : 0};
        if (QPointF::dotProduct(scaleAxis,scaleAxis)<1e-12)
            scaleAxis={m_rx*qMax(1.,m_box.width()),m_ry*qMax(1.,m_box.height())};
        delta=scaleAxis*(QPointF::dotProduct(delta,scaleAxis)/QPointF::dotProduct(scaleAxis,scaleAxis));
    }
    const auto box=m_moveBounds.translated(delta);
    QPointF target=point;
    if (moving) target=box.topLeft();
    if (resize) target=m_box.center()+QPointF(m_rx*m_box.width()/2,m_ry*m_box.height()/2)+delta;
    if (rod) target=m_original.first().geometryHandles().at(m_geometryHandle)+delta;

    // Resolve the position first. A dimension or point snap may also align
    // several edges, even when only one axis drives a proportional resize.
    auto withAlignments=[&](QPointF result) {
        if (!m_guides || m_targets.isEmpty()) return result;
        const auto offset=result-point;
        const auto end=target+offset;
        const auto area=moving ? box.translated(offset)
            : drawing ? QRectF(m_press,end).normalized() : QRectF(end,QSizeF(0,0));
        const double extension=16*unitsPerPixel();
        const double limit=objects ? 1e-6 : tolerance;
        for (int axis=0;axis<2;++axis) {
            if (resize && !(axis ? m_ry : m_rx)) continue;
            auto orient=[axis](QRectF r) {
                return axis ? QRectF(r.topLeft().transposed(),r.size().transposed()) : r;
            };
            const auto b=orient(area);
            const auto cursor=axis ? end.y() : end.x();
            bool found=false;
            for (double from : {b.left(),b.center().x(),b.right()}) {
                if (!moving && from!=cursor) continue;
                double best=limit, pos=0, lo=b.top(), hi=b.bottom();
                bool matched=false;
                for (const auto &other : std::as_const(m_targets)) {
                    const auto t=orient(other);
                    for (double x : {t.left(),t.center().x(),t.right()}) {
                        const auto distance=qAbs(x-from);
                        if (distance>best) continue;
                        if (!matched || distance<best) {
                            matched=true;
                            best=distance;
                            pos=x;
                            lo=b.top();
                            hi=b.bottom();
                        }
                        if (x==pos) {
                            lo=qMin(lo,t.top());
                            hi=qMax(hi,t.bottom());
                        }
                    }
                }
                if (matched) {
                    found=true;
                    lo-=extension;
                    hi+=extension;
                    m_guideLines.append(axis ? QLineF(lo,pos,hi,pos) : QLineF(pos,lo,pos,hi));
                }
                if (!moving || b.width()==0) break;
            }
            if (found) m_guideLabels<<(axis ? "水平对齐" : "垂直对齐");
        }
        return result;
    };

    // A true two-dimensional hit wins over projected coordinates.
    if (compare && !moving && !resize) {
        double best=tolerance;
        std::optional<QPointF> hit;
        SnapKind kind=SnapKind::End;
        auto consider=[&](QPointF p,SnapKind type) {
            const auto distance=QLineF(p,target).length();
            if (distance<=best && (!hit || distance<best)) { best=distance; hit=p; kind=type; }
        };
        for (const auto &p : std::as_const(m_anchors)) consider(p.position,p.kind);
        for (const auto &p : std::as_const(m_pending)) consider(p,SnapKind::End);
        // Only segments crossing the tolerance box can intersect under the pointer.
        QVector<QLineF> nearby;
        for (const auto &line : std::as_const(m_segments)) {
            if (best==0) break;
            if (!QRectF(line.p1(),line.p2()).normalized().adjusted(-best,-best,best,best).contains(target)) continue;
            for (const auto &other:std::as_const(nearby)) {
                QPointF cross;
                if (line.intersects(other,&cross)==QLineF::BoundedIntersection)
                    consider(cross,SnapKind::Intersection);
            }
            nearby.append(line);
        }
        if (m_dragging && (m_tool=="line" || m_tool=="arrow" || m_tool=="pen")) {
            const auto from=m_pending.isEmpty()?m_press:m_pending.last();
            for (const auto &circle:std::as_const(m_unitCircles)) {
                const QPointF v=circle.inverted().map(from);
                const double d=QPointF::dotProduct(v,v);
                if (d<=1) continue;
                const auto normal=QPointF(-v.y(),v.x())*std::sqrt(d-1);
                consider(circle.map((v+normal)/d),SnapKind::Tangent);
                consider(circle.map((v-normal)/d),SnapKind::Tangent);
            }
        }
        if (hit) {
            const double r=7*unitsPerPixel();
            if (!objects) m_guideLines={{*hit-QPointF(r,0),*hit+QPointF(r,0)},{*hit-QPointF(0,r),*hit+QPointF(0,r)}};
            m_guideLabels<<"对齐点";
            if (objects) {
                m_snapHit=SnapPoint{*hit,kind};
                return withAlignments(point+(*hit-target));
            }
        }
    }

    Match matches[2];
    for (int axis=0;axis<2;++axis) {
        const int direction=axis ? m_ry : m_rx;
        if (resize && !direction) continue;
        auto xy=[axis](QPointF p) { return axis ? p.transposed() : p; };
        auto rect=[axis](QRectF r) { return axis ? QRectF(r.topLeft().transposed(),r.size().transposed()) : r; };
        const auto p=xy(target);
        const auto b=moving ? rect(box) : QRectF(p,QSizeF(0,0));
        auto &match=matches[axis];
        auto offer=[&](double d,const QString &label,QLineF line,QLineF second=QLineF()) {
            if (qAbs(d)>tolerance || (!match.label.isEmpty() && qAbs(d)>=qAbs(match.delta))) return;
            match={d,label,{}};
            if (!line.isNull()) match.lines.append({xy(line.p1()),xy(line.p2())});
            if (!second.isNull()) match.lines.append({xy(second.p1()),xy(second.p2())});
        };
        // Keep the two closest neighbours on either side of the moving box.
        std::optional<QRectF> left,prev,right,next;
        for (const auto &other : std::as_const(m_targets)) {
            const auto t=rect(other);
            if (moving && b.bottom()>=t.top() && b.top()<=t.bottom()) {
                if (t.right()<=b.left()) {
                    if (!left || t.right()>left->right()) { prev=left; left=t; }
                    else if (!prev || t.right()>prev->right()) prev=t;
                }
                if (t.left()>=b.right()) {
                    if (!right || t.left()<right->left()) { next=right; right=t; }
                    else if (!next || t.left()<next->left()) next=t;
                }
            }
            if ((resize || drawing) && t.width()>0) {
                const double start=xy(m_press).x();
                const double factor=resize && modifiers.testFlag(Qt::ControlModifier) ? 2 : 1;
                const double sign=resize ? direction : (p.x()<start ? -1 : 1);
                const double size=resize ? rect(m_box).width()+sign*xy(delta).x()*factor : qAbs(p.x()-start);
                const double d=sign*(t.width()-size)/factor;
                if (qAbs(d)<=tolerance) {
                    const double end=p.x()+d;
                    offer(d,QString(axis?"等高 %1 px":"等宽 %1 px").arg(t.width(),0,'f',1),
                          {end-sign*t.width(),p.y(),end,p.y()},{t.left(),t.top(),t.right(),t.top()});
                }
            }
            for (double x : {t.left(),t.center().x(),t.right()}) {
                for (double from : {b.left(),b.center().x(),b.right()}) {
                    if (qAbs(x-from)<=tolerance)
                        offer(x-from,axis?"水平对齐":"垂直对齐",{});
                    if (!moving) break;
                }
            }
        }
        const double y=b.center().y();
        auto gap=[&](double d,double length,double first,double second) {
            if (length>=0 && qAbs(d)<=tolerance)
                offer(d,QString("等间距 %1 px").arg(length,0,'f',1),
                      {first,y,first+length,y},{second,y,second+length,y});
        };
        if (left && right) {
            const auto length=(right->left()-left->right()-b.width())/2;
            gap(left->right()+length-b.left(),length,left->right(),right->left()-length);
        }
        if (prev && left) {
            const auto length=left->left()-prev->right();
            gap(left->right()+length-b.left(),length,prev->right(),left->right());
        }
        if (right && next) {
            const auto length=next->left()-right->right();
            gap(right->left()-length-b.right(),length,right->left()-length,right->right());
        }
    }
    std::optional<QPointF> pivot;
    if (rod && !m_original.first().isCircle() && m_original.first().kind!=Kind::Ellipse)
        pivot=m_transformCenter;
    else if (m_dragging && (m_tool=="line" || m_tool=="arrow" || m_tool=="pen")) pivot=m_press;
    else if (m_tool=="pen" && !m_pending.isEmpty()) pivot=m_pending.last();
    else if (m_localDrag && m_pointDragOriginal.nodes.size()==2) {
        const auto &item=m_pointDragOriginal;
        const auto map=item.localToScene();
        pivot=map.map(item.nodes[0])==m_pointDragOrigin ? map.map(item.nodes[1]) : map.map(item.nodes[0]);
    }
    if (compare && pivot && matches[0].label.isEmpty() && matches[1].label.isEmpty()) {
        QLineF ray(*pivot,target);
        const int angle=(qRound(ray.angle()/15)*15)%360;
        ray.setAngle(angle);
        if (angle%180==0) ray.setP2({target.x(),pivot->y()});
        if (angle%180==90) ray.setP2({pivot->x(),target.y()});
        if (ray.length()>2*tolerance && QLineF(target,ray.p2()).length()<=tolerance) {
            m_guideLines.append(ray);
            m_guideLabels<<QString("%1°").arg(angle);
            if (objects) return withAlignments(rod ? point+(ray.p2()-target) : ray.p2());
        }
    }
    // A proportional resize has only one free dimension. Keep the nearest
    // compatible target and propagate its correction along the scaling axis.
    int constrained=-1;
    if (!scaleAxis.isNull()) {
        double best=std::numeric_limits<double>::infinity();
        for (int axis=0;axis<2;++axis) {
            const auto component=axis ? scaleAxis.y() : scaleAxis.x();
            if (qFuzzyIsNull(component) || matches[axis].label.isEmpty()) continue;
            const auto distance=qAbs(matches[axis].delta/component);
            if (distance<best) { constrained=axis; best=distance; }
        }
        if (constrained<0 || !objects)
            constrained=qAbs(scaleAxis.x())>=qAbs(scaleAxis.y()) ? 0 : 1;
    }
    QPointF correction;
    for (int axis=0;axis<2;++axis) {
        if (resize && !(axis ? m_ry : m_rx)) continue;
        if (constrained>=0 && constrained!=axis) continue;
        const auto &match=matches[axis];
        double &d=axis ? correction.ry() : correction.rx();
        if (!match.label.isEmpty()) {
            m_guideLines+=match.lines;
            m_guideLabels<<match.label;
            if (objects) { d=match.delta; continue; }
        }
        if (!m_snap) continue;
        const auto value=axis ? target.y() : target.x();
        for (int step : {m_grid ? qMax(1,m_gridStep) : 0,m_pixels ? 1 : 0}) {
            if (!step) continue;
            const auto offset=std::round(value/step)*step-value;
            if (qAbs(offset)>tolerance) continue;
            d=offset;
            m_guideLabels<<(step==1?"像素":"网格");
            break;
        }
    }
    if (constrained>=0 && !correction.isNull())
        correction=scaleAxis*(constrained ? correction.y()/scaleAxis.y() : correction.x()/scaleAxis.x());
    return withAlignments(point+correction);
}

void BoardItem::paintSnapMarker(QPainter *p) const
{
    p->save();
    p->translate(m_viewOrigin+m_snapHit->position*m_viewScale);
    p->setRenderHint(QPainter::Antialiasing);
    p->setBrush(Qt::white);
    p->setPen(QPen(overlay("smartGuide"),1.7));
    switch (m_snapHit->kind) {
    case SnapKind::End: p->drawRect(-4,-4,8,8); break;
    case SnapKind::Middle: p->drawPolygon(QPolygonF{{0,-5},{5,4},{-5,4}}); break;
    case SnapKind::Center: p->drawEllipse(-5,-5,10,10);p->drawLine(-7,0,7,0);p->drawLine(0,-7,0,7);break;
    case SnapKind::Intersection: p->drawLine(-5,-5,5,5);p->drawLine(-5,5,5,-5);break;
    case SnapKind::Tangent: p->drawEllipse(-4,0,8,8);p->drawLine(-7,0,7,0);break;
    }
    p->restore();
}

void BoardItem::paintGuides(QPainter *painter) const
{
    if (m_guideLabels.isEmpty()) return;
    painter->save();
    const auto screen=[this](QPointF p) { return m_viewOrigin+p*m_viewScale; };
    painter->setPen(QPen(overlay("smartGuide"),1,Qt::DashLine));
    for (const auto &line : m_guideLines) {
        const auto a=screen(line.p1()), b=screen(line.p2());
        painter->drawLine(a,b);
        for (const auto &p : {a,b}) painter->drawEllipse(p,2,2);
    }
    auto labels=m_guideLabels;
    labels.removeDuplicates();
    const auto text=labels.join("  ·  ");
    auto font=painter->font();
    font.setPixelSize(12);
    painter->setFont(font);
    const double w=painter->fontMetrics().horizontalAdvance(text)+18;
    const auto pos=screen(m_guidePosition)+QPointF(16,18);
    const QRectF tag(qMax(0.,qMin(pos.x(),width()-w-4)),qMax(0.,qMin(pos.y(),height()-28)),w,24);
    painter->setPen(Qt::NoPen);
    painter->setBrush(overlay("guideBadge"));
    painter->drawRoundedRect(tag,8,8);
    painter->setPen(overlay("guideText"));
    painter->drawText(tag,Qt::AlignCenter,text);
    painter->restore();
}
} // namespace trace
