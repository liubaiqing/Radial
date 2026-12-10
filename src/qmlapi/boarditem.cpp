#include "qmlapi/boarditem.h"

#include <QDebug>
#include <QGuiApplication>
#include <QStyleHints>
#include <QMouseEvent>
#include <QPainter>
#include <QtMath>

#include "qmlapi/backend.h"
#include "services/formula.h"

namespace trace {

BoardItem::BoardItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setFlag(QQuickItem::ItemIsFocusScope, true);
}

void BoardItem::setBackend(Backend *backend)
{
    if (m_backend == backend)
        return;
    if (m_backend)
        disconnect(m_backend, nullptr, this, nullptr);
    m_backend = backend;
    m_renderBounds.clear();
    if (m_backend) {
        connect(m_backend,&Backend::changed,this,[this] {
            m_renderBounds.clear();
            update();
        });
        connect(m_backend,&Backend::partPreviewChanged,this,[this] {
            const auto &doc=m_backend->document();
            if (!doc.items.isEmpty() && m_renderBounds.size()==doc.items.size()) {
                const auto *changed=doc.find(m_backend->selectedPart().id);
                if (changed) {
                    const auto index=changed-doc.items.constData();
                    m_renderBounds[index]=changed->sceneBounds().adjusted(-2,-2,2,2);
                }
            }
            update();
        });
    }
    connect(&FormulaService::instance(),&FormulaService::rendered,this,[this] {
        m_renderBounds.clear();
        update();
    });
    emit backendChanged();
    update();
}

void BoardItem::setTool(const QString &tool)
{
    if (m_tool == tool)
        return;
    cancelPending();
    m_tool = tool;
    emit toolChanged();
    update();
}

void BoardItem::setPendingSymbol(const QString &symbol)
{
    if (m_pendingSymbol == symbol)
        return;
    m_pendingSymbol = symbol;
    m_lastPlacement.reset();
    emit pendingSymbolChanged();
    update();
}

void BoardItem::cancelPending()
{
    finishPointDrag(false);
    if (m_dragSnapshotTaken && m_backend) {
        for (const auto &old : m_original)
            if (auto *item = m_backend->document().find(old.id)) *item = old;
        m_backend->touch();
    }
    m_original.clear();
    m_dragSnapshotTaken = m_marquee = false;
    m_pending.clear();
    m_handles.clear();
    m_dragging = false;
    emit draggingChanged();
    m_moved = false;
    emit pendingPathChanged(0);
    update();
}

void BoardItem::setFineTune(bool value)
{
    if (value==m_fineTune) return;
    cancelPending();
    m_fineTune=value;
    if (m_backend) m_backend->clearPartSelection();
    emit fineTuneChanged();
    update();
}

Item BoardItem::componentAt(QPointF position) const
{
    Item item=Item::mathShape(m_pendingSymbol,m_polygonSides);
    if (!item.shape.isEmpty()) {
        item.pos=position-item.geometryCenter();
        return item;
    }
    item.kind = Kind::Symbol;
    item.symbol = m_pendingSymbol;
    item.pos = position;
    Backend::applyDefaultStyle(item);
    return item;
}

bool BoardItem::pathTool() const
{
    return m_tool == "pen" || m_tool == "curve" || m_tool == "cubic" ||
           m_tool == "spline" || m_tool == "arc";
}

bool BoardItem::drawingTool() const
{
    return pathTool() || m_tool == "line" || m_tool == "arrow" || m_tool == "rect" ||
           m_tool == "ellipse" || m_tool == "place" || m_tool == "text" || m_tool == "formula" || m_tool == "cut";
}

QPolygonF BoardItem::pointsThrough(QPointF end, bool dragging) const
{
    QPolygonF points(m_pending);
    if (m_tool == "cubic") {
        const auto anchor = dragging ? m_press : end;
        if (points.isEmpty() || anchor != points.last()) points.append(anchor);
        return points;
    }
    if (dragging && points.isEmpty() && (m_tool == "curve" || m_tool == "pen"))
        points.append(m_press);
    if (dragging && m_tool == "curve" && points.size()%2 == 1) {
        const QPointF start = points.last(), delta = end-start;
        const bool straightSweep = QLineF(start,m_press).length() <= 2 * unitsPerPixel();
        points.append(straightSweep ? start+(delta+QPointF(delta.y(),-delta.x()))/2 : m_press);
    }
    if (points.isEmpty() || end != points.last())
        points.append(end);
    return points;
}

namespace {
QPointF cubicTangent(const QPolygonF &anchors, const QPolygonF &handles, int index)
{
    const QPointF manual = handles.value(index);
    if (!manual.isNull())
        return manual;

    if (anchors.size() == 2 && handles.value(0).isNull() && handles.value(1).isNull()) {
        const QPointF chord = anchors.last() - anchors.first();
        const QPointF normal(chord.y(), -chord.x());
        return chord / 3 + normal * (index == 0 ? 0.18 : -0.18);
    }

    const int first = qMax(0, index - 1);
    const int last = qMin(int(anchors.size()) - 1, index + 1);
    return (anchors.at(last) - anchors.at(first)) / 6;
}
}

std::optional<Item> BoardItem::curveItem(const QPolygonF &points, const QPolygonF &handles) const
{
    if (points.isEmpty())
        return std::nullopt;
    Item item;
    item.kind = Kind::Curve;
    item.width = 0.8 * 4 / 3;
    item.pos = points.first();
    item.nodes.append(QPointF());
    if (m_tool == "curve" || m_tool == "arc") {
        for (int i=2; i<points.size(); i+=2) {
            const int from = item.nodes.size()-1;
            const QPointF through = points.at(i-1)-item.pos, end = points.at(i)-item.pos;
            if (m_tool == "arc" && Item::circularArc(item.nodes.last(),through,end).isEmpty())
                break;
            item.nodes.append(end);
            item.edges.append({from,from+1,true,through,{}, {},
                               m_tool == "arc" ? CurveForm::Arc : CurveForm::Quadratic});
        }
    } else {
        for (int i=1; i<points.size(); ++i) {
            const QPointF start = points.at(i-1)-item.pos, end = points.at(i)-item.pos;
            item.nodes.append(end);
            if (m_tool == "spline") {
                item.edges.append({i-1,i,true,{},{},{},CurveForm::Spline});
                continue;
            }
            const QPointF outgoing = cubicTangent(points,handles,i-1);
            const QPointF incoming = cubicTangent(points,handles,i);
            item.edges.append({i-1,i,true,start+outgoing,end-incoming,{},CurveForm::Cubic});
            if (i > 1 && !outgoing.isNull())
                item.nodeModes[QString::number(i-1)] = "smooth";
        }
    }
    if (item.edges.isEmpty())
        return std::nullopt;
    Backend::applyDefaultStyle(item);
    return item;
}

std::optional<Item> BoardItem::pathItem(const QPolygonF &points) const
{
    if (m_tool != "pen") return curveItem(points,m_handles);
    if (points.size()<2) return std::nullopt;

    Item item;
    item.pos = points.first();
    item.points.reserve(points.size());
    for (const auto &point : points)
        item.points.append(point-item.pos);
    Backend::applyDefaultStyle(item);
    return item;
}

std::optional<Item> BoardItem::dragItem(QPointF end) const
{
    const double minimumSize = 2 * unitsPerPixel();
    Item item;
    if (m_tool == "line" || m_tool == "arrow") {
        if (QLineF(m_press, end).length() <= minimumSize)
            return std::nullopt;
        item.kind = m_tool == "line" ? Kind::Path : Kind::Arrow;
        item.pos = m_press;
        item.points = {QPointF(), end - m_press};
        item.width = 0.8 * 4 / 3;
    } else if (m_tool == "rect" || m_tool == "ellipse") {
        const QRectF box = QRectF(m_press, end).normalized();
        if (box.width() <= minimumSize || box.height() <= minimumSize)
            return std::nullopt;
        item.kind = m_tool == "rect" ? Kind::Rect : Kind::Ellipse;
        item.pos = box.topLeft();
        item.w = box.width();
        item.h = box.height();
    } else {
        return std::nullopt;
    }
    Backend::applyDefaultStyle(item);
    return item;
}

void BoardItem::finishPendingPath()
{
    if (!drawingTool()) return;
    const auto item = m_backend && pathTool() ? pathItem(m_pending) : std::nullopt;
    cancelPending();
    setPendingSymbol("");
    if (item) {
        m_backend->addDrawnItem(*item);
        emit interactionFinished();
    }
    emit drawingFinished();
}

void BoardItem::setViewOrigin(QPointF origin)
{
    if (origin==m_viewOrigin) return;
    m_viewOrigin=origin;
    update();
    emit viewChanged();
}

void BoardItem::setViewScale(qreal scale)
{
    if (scale<=0 || !qIsFinite(scale) || qFuzzyCompare(scale,m_viewScale)) return;
    m_viewScale=scale;
    update();
    emit viewChanged();
}

QPointF BoardItem::toScene(const QPointF &local) const
{
    return (local-m_viewOrigin)/m_viewScale;
}

bool BoardItem::contains(const QPointF &point) const
{
    return m_backend && QQuickPaintedItem::contains(point);
}

void BoardItem::setSnapEnabled(bool enabled)
{
    if (m_snap == enabled)
        return;
    m_snap = enabled;
    emit snapEnabledChanged();
}

QPointF BoardItem::snap(const QPointF &point) const
{
    if (!m_snap)
        return point;
    constexpr double grid = 8.0;
    return QPointF(qRound(point.x() / grid) * grid, qRound(point.y() / grid) * grid);
}

namespace {
QVector<QPointF> boxHandles(const QRectF &box)
{
    return {box.topLeft(),{box.center().x(),box.top()},{box.right(),box.top()},
            {box.right(),box.center().y()},box.bottomRight(),{box.center().x(),box.bottom()},
            box.bottomLeft(),{box.left(),box.center().y()}};
}

}

bool BoardItem::pickTransformHandle(QPointF point)
{
    const auto &document=m_backend->document();
    const auto *item=document.selection.size()==1 ? document.find(*document.selection.cbegin()) : nullptr;
    if (document.selection.isEmpty()) return false;
    if (m_fineTune && item) {
        auto geometry=*item;
        if (geometry.ensureEdges()) return false;
    }
    const double unit=unitsPerPixel();
    const auto box=document.selectionBounds();
    const auto frame=box.adjusted(-5*unit,-5*unit,5*unit,5*unit);
    const auto path=item && item->clip.isEmpty() ? item->scenePath() : QPainterPath{};
    m_box=path.isEmpty() ? box : path.boundingRect();
    m_transformCenter=item ? item->geometryCenter() : box.center();
    double nearest=5.5*unit;
    if (!m_fineTune && item) {
        const auto rods=item->geometryHandles();
        for (int i=0;i<rods.size();++i) {
            const double distance=QLineF(rods.at(i),point).length();
            if (distance<=nearest && QLineF(m_transformCenter,rods.at(i)).length()>1e-6) {
                m_geometryHandle=i;
                nearest=distance;
            }
        }
    }
    const auto handles=boxHandles(frame);
    static const QPoint sides[]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0}};
    for (int i=0;i<handles.size();++i) {
        const double distance=QLineF(handles.at(i),point).length();
        if (distance>=nearest) continue;
        nearest=distance;
        m_geometryHandle=-1;
        m_rx=sides[i].x();
        m_ry=sides[i].y();
    }
    return m_geometryHandle>=0 || m_rx || m_ry;
}

void BoardItem::updateTransform(Qt::KeyboardModifiers modifiers)
{
    const QPointF delta=m_cursor-m_press;
    QTransform transform;
    QRectF resizedBox;
    double constrainedScale=1;
    if (m_geometryHandle>=0) {
        const auto &item=m_original.first();
        const auto vector=item.geometryHandles().at(m_geometryHandle)-m_transformCenter;
        const auto target=vector+delta;
        transform.translate(m_transformCenter.x(),m_transformCenter.y());
        if (item.kind==Kind::Ellipse && item.geometryHandles().size()==2) {
            const auto local=item.localToScene().inverted();
            const auto from=local.map(m_transformCenter+vector)-local.map(m_transformCenter);
            const auto to=local.map(m_transformCenter+target)-local.map(m_transformCenter);
            const bool horizontal=m_geometryHandle==0;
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
        transform=QTransform::fromTranslate(-m_transformCenter.x(),-m_transformCenter.y())*transform;
    } else {
        const bool centered=modifiers.testFlag(Qt::ControlModifier);
        const bool shift=modifiers.testFlag(Qt::ShiftModifier);
        const auto anchor=centered ? m_transformCenter : shift ? m_box.topLeft()
                         : m_box.center()-QPointF(m_rx*m_box.width()/2,m_ry*m_box.height()/2);
        const auto handle=m_box.center()+QPointF(m_rx*m_box.width()/2,m_ry*m_box.height()/2);
        auto factor=[](double direction,double length,double delta,double fromPivot) {
            if (!direction) return 1.;
            return qBound(.01,1+direction*delta/qMax(1.,qAbs(fromPivot)>1e-6?qAbs(fromPivot):length),100.);
        };
        double sx=factor(m_rx,m_box.width(),delta.x(),centered?handle.x()-anchor.x():m_box.width());
        double sy=factor(m_ry,m_box.height(),delta.y(),centered?handle.y()-anchor.y():m_box.height());
        const bool uniform=m_locked || shift ||
                           (m_original.size()==1 && m_original.first().preservesProportions());
        if (uniform) {
            // Measure pointer motion along the handle's scaling direction.
            QPointF axis(m_rx ? handle.x()-anchor.x() : 0,
                         m_ry ? handle.y()-anchor.y() : 0);
            if (QPointF::dotProduct(axis,axis)<1e-12)
                axis=QPointF(m_rx*qMax(1.,m_box.width()),m_ry*qMax(1.,m_box.height()));
            const double change=QPointF::dotProduct(delta,axis)/QPointF::dotProduct(axis,axis);
            sx=sy=qBound(.01,1+change,100.);
        }
        transform.translate(anchor.x(),anchor.y());
        transform.scale(sx,sy);
        transform.translate(-anchor.x(),-anchor.y());
        if (m_original.size()>1 && sx!=sy) {
            resizedBox=transform.mapRect(m_box);
            constrainedScale=qMin(sx,sy);
        }
    }
    for (const auto &original:m_original) {
        if (auto *item=m_backend->document().find(original.id)) {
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
                fitOffset(bounds.left()-m_box.left(),m_box.width()-bounds.width(),
                          resizedBox.width()-constrainedScale*bounds.width()),
                fitOffset(bounds.top()-m_box.top(),m_box.height()-bounds.height(),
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

double BoardItem::unitsPerPixel() const
{
    return 1/m_viewScale;
}

void BoardItem::beginPointDrag(const Item &item,QPointF pivot,QPointF click)
{
    m_pointDragOriginal=item;
    m_pointDragOrigin=m_pointDragLast=pivot;
    m_pointDragClick=click;
    m_pointDragChanged=false;
    m_localDrag=true;
    emit draggingChanged();
}

void BoardItem::updatePointDrag(QPointF scenePoint)
{
    if (!m_localDrag || !m_backend || m_backend->selectedPart().id!=m_pointDragOriginal.id) return;
    if (!m_pointDragChanged && QLineF(scenePoint,m_pointDragClick).length()<0.5*unitsPerPixel()) return;
    const auto point=snap(m_pointDragOrigin+scenePoint-m_pointDragClick);
    if (QLineF(point,m_pointDragLast).length()<1e-7) return;
    QVariantMap fields{{"x",point.x()},{"y",point.y()}};
    if (m_curveHandle) {
        fields["handle"] = m_curveHandle;
        fields["handleEdge"] = m_handleEdge;
    }
    if (m_backend->previewPart(fields)) {
        m_pointDragLast=point;
        m_pointDragChanged=true;
    }
}

void BoardItem::finishPointDrag(bool commit)
{
    if (!m_localDrag) return;
    m_localDrag=false;
    m_curveHandle=0;
    emit draggingChanged();
    if (!m_backend || !m_pointDragChanged) return;
    m_pointDragChanged=false;
    if (commit && QLineF(m_pointDragOrigin,m_pointDragLast).length()>1e-7) {
        m_backend->commitPartPreview();
    } else if (auto *item=m_backend->document().find(m_pointDragOriginal.id)) {
        *item=m_pointDragOriginal;
        item->selected=m_backend->document().selection.contains(item->id);
        m_backend->touch();
    }
}

void BoardItem::mouseUngrabEvent()
{
    m_rightPress.reset();
    if (m_dragging)
        cancelPending();
    finishPointDrag(false);
    QQuickPaintedItem::mouseUngrabEvent();
}

void BoardItem::paint(QPainter *painter)
{
    if (!m_backend) {
        qWarning("BoardItem::paint 无 backend");
        return;
    }

    const Document &document = m_backend->document();
    painter->setRenderHint(QPainter::Antialiasing, true);
    // Rasterize only this viewport at its own DPR. Camera zoom is part of
    // the painter transform, so the scene graph never stretches a board texture.
    const QRectF visible=QRectF(toScene({0,0}),toScene({width(),height()}));
    if (visible.isEmpty()) return;
    painter->save();
    painter->translate(m_viewOrigin);
    painter->scale(m_viewScale,m_viewScale);
    painter->setClipRect(visible,Qt::IntersectClip);
    if (m_renderBounds.size()!=document.items.size()) {
        m_renderBounds.clear();
        m_renderBounds.reserve(document.items.size());
        for (const auto &item:document.items)
            m_renderBounds.append(item.sceneBounds().adjusted(-2,-2,2,2));
    }
    document.paint(painter,visible,m_renderBounds);
    if (!document.selection.isEmpty()) {
        const auto part=m_fineTune ? m_backend->selectedPart() : Backend::PartSelection{};
        const auto id=document.selection.size()==1?*document.selection.cbegin():QString{};
        const auto *target=document.find(id);
        auto geometry=target?*target:Item{};
        const bool hasEdges=m_fineTune && target && geometry.ensureEdges();
        const auto map=geometry.localToScene();
        const double unit=unitsPerPixel();
        const double pad=2*unit;
        QPen border(QColor("#6441D6"),1,Qt::DashLine,Qt::FlatCap,Qt::RoundJoin);
        border.setCosmetic(true);
        border.setDashPattern({2,2});
        QPen handle(QColor("#6441D6"),1);
        handle.setCosmetic(true);
        auto square=[&](QPointF p,bool active=false) {
            const double side=(active?7:6)*unit;
            painter->setPen(handle);
            painter->setBrush(active?QColor("#B8A4EF"):QColor("#E8E0FC"));
            painter->drawRect(QRectF(p.x()-side/2,p.y()-side/2,side,side));
        };
        auto circleHandle = [&](QPointF point) {
            painter->setPen(handle);
            painter->setBrush(QColor("#E8E0FC"));
            painter->drawEllipse(point,3*unit,3*unit);
        };
        auto midpoint=[](const QPainterPath &path){return path.pointAtPercent(path.percentAtLength(path.length()/2));};
        auto envelope=[&](const QPainterPath &path,double width){
            QPainterPathStroker outline;
            outline.setWidth(width+2*pad);
            outline.setCapStyle(Qt::SquareCap);
            outline.setJoinStyle(Qt::RoundJoin);
            return outline.createStroke(path);
        };
        if (hasEdges && part.edge>=0 && part.edge<geometry.edges.size()) {
            const auto &edge=geometry.edges.at(part.edge);
            const auto path=map.map(geometry.edgePath(edge));
            auto style=geometry.lineStyle;
            for (auto it=edge.style.begin();it!=edge.style.end();++it) style[it.key()]=it.value();
            double thickness=style.value("width").toDouble(geometry.width);
            if (style.value("pattern").toString()=="double") thickness*=2.7;
            auto outline=envelope(path,thickness);
            for (bool start : {false,true})
                outline=outline.united(Item::markerPath(path,start,style));
            painter->setPen(border);
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(outline);
            if (edge.curved && edge.form != CurveForm::Spline) {
                if (edge.form != CurveForm::Arc)
                    painter->drawLine(map.map(geometry.nodes.at(edge.from)),map.map(edge.c1));
                circleHandle(map.map(edge.c1));
                if (edge.form == CurveForm::Cubic) {
                    painter->drawLine(map.map(geometry.nodes.at(edge.to)),map.map(edge.c2));
                    circleHandle(map.map(edge.c2));
                } else if (edge.form == CurveForm::Quadratic) {
                    painter->setPen(border);
                    painter->drawLine(map.map(geometry.nodes.at(edge.to)),map.map(edge.c1));
                }
            }
            square(map.map(geometry.nodes.at(edge.from)));
            square(map.map(geometry.nodes.at(edge.to)));
            square(midpoint(path));
        } else if (hasEdges) {
            const auto path=map.map(geometry.localPath());
            painter->setPen(border);
            painter->setBrush(Qt::NoBrush);
            {
                bool closed=true;
                int first=-1,previous=-1;
                for (const auto &edge:geometry.edges) {
                    if (edge.from!=previous) {
                        if (previous>=0 && previous!=first) closed=false;
                        first=edge.from;
                    }
                    previous=edge.to;
                }
                closed=closed && first==previous;
                const auto outline=envelope(path,geometry.width);
                painter->drawPath(closed?outline.united(path):outline);
            }
            for (int i=0;i<geometry.nodes.size();++i) square(map.map(geometry.nodes.at(i)),i==part.node);
            for (const auto &edge:geometry.edges) square(midpoint(map.map(geometry.edgePath(edge))));
            if (part.node >= 0) {
                const QPointF anchor = map.map(geometry.nodes.at(part.node));
                for (const auto &edge : geometry.edges) {
                    if (!edge.curved || edge.form != CurveForm::Cubic) continue;
                    if (edge.from != part.node && edge.to != part.node) continue;
                    const QPointF tip = map.map(edge.from == part.node ? edge.c1 : edge.c2);
                    if (tip == anchor) continue;
                    painter->setPen(border);
                    painter->drawLine(anchor,tip);
                    circleHandle(tip);
                }
            }
        } else {
            const auto box=document.selectionBounds().adjusted(-5*unit,-5*unit,5*unit,5*unit);
            painter->setPen(border);
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(box);
            for (const auto &p:boxHandles(box)) square(p);
            if (!m_fineTune && target) {
                const auto center=target->geometryCenter();
                for (const auto &tip:target->geometryHandles()) {
                    painter->setPen(border);
                    painter->drawLine(center,tip);
                    circleHandle(tip);
                }
            }
        }
    }
    if (!document.selection.isEmpty()) {
        const double radius=1.9*unitsPerPixel();
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor("#D3262E"));
        for (const auto &id:document.selection) {
            const auto *item=document.find(id);
            if (!item || !document.isVisible(*item)) continue;
            const auto center=item->geometryCenter();
            if (visible.contains(center)) painter->drawEllipse(center,radius,radius);
        }
    }

    if (m_dragging && m_moved && m_marquee) {
        QPen pen(QColor(QStringLiteral("#8A68CD")), 1.5);
        pen.setDashPattern({4, 3});
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(QRectF(m_press, m_cursor).normalized());
    } else if (m_dragging && m_moved && m_tool == "cut") {
        painter->setPen(QPen(QColor(QStringLiteral("#CE425D")), 2));
        painter->drawLine(m_press, m_cursor);
    } else if (pathTool()) {
        const bool sweeping = m_dragging && QLineF(m_press, m_cursor).length() > 2 * unitsPerPixel();
        const auto points = m_dragging || (m_pointerOnBoard && !m_pending.isEmpty())
                                ? pointsThrough(m_cursor, sweeping) : QPolygonF(m_pending);
        QPolygonF handles = m_handles;
        if (m_tool == "cubic" && points.size()>m_pending.size())
            handles.append(sweeping ? m_cursor-m_press : QPointF());
        const auto item = m_tool == "pen" ? pathItem(points) : curveItem(points,handles);
        if (item) document.paintItem(painter,*item);
        if (m_tool == "cubic" && sweeping) {
            QPen pen(QColor("#8A68CD"),1);
            pen.setCosmetic(true);
            painter->setPen(pen);
            painter->setBrush(Qt::NoBrush);
            const QPointF other = 2*m_press-m_cursor;
            painter->drawLine(other,m_cursor);
            const double radius = 2.5 * unitsPerPixel();
            painter->drawEllipse(other,radius,radius);
            painter->drawEllipse(m_cursor,radius,radius);
        }
    } else if (m_dragging) {
        if (const auto item = dragItem(m_cursor))
            document.paintItem(painter,*item);
    }

    if (m_tool == "place" && !m_pendingSymbol.isEmpty() &&
        (m_dragging || (m_pointerOnBoard && m_lastPlacement != m_cursor)))
        document.paintItem(painter,componentAt(m_cursor));

    if (!m_pending.isEmpty()) {
        QPen pen(QColor(QStringLiteral("#8A68CD")), 1);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        const double radius = 2.5 * unitsPerPixel();
        for (int i=0; i<m_pending.size(); ++i) {
            const QPointF point = m_pending.at(i);
            const bool guide = (m_tool == "curve" || m_tool == "arc") && i%2 == 1;
            if (guide) painter->drawEllipse(point,radius,radius);
            else painter->drawRect(QRectF(point-QPointF(radius,radius),QSizeF(2*radius,2*radius)));
        }
    }
    painter->restore();
}

void BoardItem::selectObjectOrGroup(const QString &id)
{
    Document &document = m_backend->document();
    const Item *target = document.find(id);
    if (!target || target->selected)
        return;

    document.selectLayers({document.outerGroup(id)});
}

void BoardItem::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::RightButton && m_backend) {
        if (!m_localDrag && (!m_dragging || drawingTool()))
            m_rightPress = event->position();
        event->accept();
        return;
    }
    if (!m_backend || event->button() != Qt::LeftButton) {
        QQuickPaintedItem::mousePressEvent(event);
        return;
    }
    m_press = snap(toScene(event->position()));
    m_cursor = m_press;
    m_moved = false;

    Document &document = m_backend->document();

    m_rx=m_ry=0;
    m_geometryHandle=-1;
    const bool onObjectHandle=m_tool=="select" && pickTransformHandle(toScene(event->position()));
    if (m_fineTune && m_tool=="select" && !onObjectHandle && !(event->modifiers() & (Qt::ShiftModifier|Qt::AltModifier))) {
        const auto point=toScene(event->position());
        const double tolerance=6*unitsPerPixel();
        m_curveHandle=0;
        const auto part=m_backend->selectedPart();
        if (const auto *target=document.find(part.id);target && target->selected) {
            auto geometry=*target;
            if (geometry.ensureEdges()) {
                const auto map = geometry.localToScene();
                for (int index=0; index<geometry.edges.size(); ++index) {
                    const auto &edge = geometry.edges.at(index);
                    if (!edge.curved || edge.form == CurveForm::Spline) continue;
                    const bool cubic = edge.form == CurveForm::Cubic;
                    const bool first = part.edge == index || (cubic && part.node == edge.from);
                    const bool second = cubic && (part.edge == index || part.node == edge.to);
                    const auto p1 = map.map(edge.c1), p2 = map.map(edge.c2);
                    if (first && (!cubic || edge.c1!=geometry.nodes.at(edge.from)) && QLineF(p1,point).length()<=tolerance)
                        m_curveHandle = 1;
                    else if (second && edge.c2!=geometry.nodes.at(edge.to) && QLineF(p2,point).length()<=tolerance)
                        m_curveHandle = 2;
                    if (m_curveHandle) {
                        m_handleEdge = index;
                        beginPointDrag(*target,m_curveHandle==1 ? p1 : p2,point);
                        event->accept();
                        return;
                    }
                }
            }
        }

        const auto objectHits=document.hitTestAll(point,4);
        for (auto it=document.items.crbegin();it!=document.items.crend();++it) {
            const auto &item=*it;
            if (!document.isEditable(item)) continue;
            const auto bounds=item.selectionBounds().adjusted(-tolerance,-tolerance,tolerance,tolerance);
            if (!bounds.contains(point)) continue;
            const auto map=item.localToScene();
            if (!item.clip.isEmpty() && !QPolygonF(item.clip).containsPoint(map.inverted().map(point),Qt::OddEvenFill)) continue;
            auto geometry=item;
            if (geometry.ensureEdges()) {
                for (int i=0;i<geometry.nodes.size();++i) {
                    if (QLineF(map.map(geometry.nodes[i]),point).length()>tolerance) continue;
                    m_backend->selectPart(item.id,-1,i);
                    beginPointDrag(item,map.map(geometry.nodes.at(i)),point);
                    event->accept();
                    return;
                }
                QPainterPathStroker hit;
                hit.setWidth(2*tolerance);
                for (int i=0;i<geometry.edges.size();++i) {
                    if (!hit.createStroke(map.map(geometry.edgePath(geometry.edges[i]))).contains(point)) continue;
                    Item original=item;
                    original.selected=true;
                    m_backend->selectPart(item.id,i);
                    m_original={original};
                    m_rx=m_ry=0;
                    m_marquee=false;
                    m_dragging=true;
                    emit draggingChanged();
                    event->accept();
                    return;
                }
            }
            if (objectHits.contains(item.id)) break;
        }
    }
    if (m_tool=="select") m_backend->clearPartSelection();
    if (m_tool == QLatin1String("select")) {
        m_original.clear();
        m_marquee = false;
        const QPointF raw = toScene(event->position());
        const QVector<QString> hits = document.hitTestAll(raw, 4*unitsPerPixel());
        if (onObjectHandle) {
            m_dragging = true;
            emit draggingChanged();
        } else
        if (event->modifiers() & Qt::ShiftModifier) {
            if (!document.selection.contains(hits.value(0))) {
                if (!hits.isEmpty())
                    document.toggleSelection(hits.value(0));
            } else {
                document.toggleSelection(hits.value(0));
            }
        } else if (!hits.isEmpty()) {
            selectObjectOrGroup(hits.first());
            m_dragging = true;
            emit draggingChanged();
        } else {
            document.clearSelection();
            m_marquee = m_dragging = true;
            emit draggingChanged();
        }
        for (const auto &item : document.items)
            if (item.selected) m_original.append(item);
        m_backend->touch();
        event->accept();
        return;
    }

    if (m_tool == QLatin1String("text") || m_tool == QLatin1String("formula")) {
        emit textRequested(m_press);
        event->accept();
        return;
    }

    m_dragging = true;
    emit draggingChanged();
    if (m_tool == "place")
        update();
    event->accept();
}

void BoardItem::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_backend) {
        QQuickPaintedItem::mouseMoveEvent(event);
        return;
    }
    if (m_rightPress && QLineF(*m_rightPress, event->position()).length() >
            QGuiApplication::styleHints()->startDragDistance())
        m_rightPress.reset();
    if (!(event->buttons() & Qt::LeftButton) && (event->buttons() & Qt::RightButton))
        return;
    m_cursor = snap(toScene(event->position()));
    if (m_localDrag) {
        updatePointDrag(toScene(event->position()));
        event->accept();
        return;
    }
    if (!m_dragging) {
        if (m_tool=="place" || !m_pending.isEmpty()) update();
        return;
    }
    if (!m_moved && QLineF(m_press, m_cursor).length() > 2*unitsPerPixel())
        m_moved = true;

    if (m_tool == QLatin1String("select") && m_moved) {
        Document &document = m_backend->document();
        if (m_marquee) { update(); return; }
        const bool transforming=m_rx || m_ry || m_geometryHandle>=0;
        if (transforming && !m_dragSnapshotTaken)
            document.pushState();
        m_dragSnapshotTaken = true;
        if (transforming) {
            updateTransform(event->modifiers());
            m_backend->touch();
            update();
            return;
        }
        const QPointF delta = m_cursor - m_press;
        m_press = m_cursor;
        for (Item &item : document.items) {
            if (item.selected)
                item.pos += delta;
        }
        m_backend->touch();
    }
    update();
    event->accept();
}

void BoardItem::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::RightButton) {
        const auto press = m_rightPress;
        m_rightPress.reset();
        const auto point = event->position();
        if (m_backend && press && contains(point) &&
            QLineF(*press, point).length() <= QGuiApplication::styleHints()->startDragDistance()) {
            if (drawingTool()) {
                finishPendingPath();
                event->accept();
                return;
            }
            if (dragging()) return;
            Document &document = m_backend->document();
            if (const Item *target = document.hitTest(toScene(point), 4 * unitsPerPixel())) {
                if (!target->selected) {
                    const QString id = target->id;
                    selectObjectOrGroup(id);
                    m_backend->clearPartSelection();
                    m_backend->touch();
                }
                emit objectMenuRequested(point);
            }
        }
        event->accept();
        return;
    }
    if (!m_backend) {
        QQuickPaintedItem::mouseReleaseEvent(event);
        return;
    }
    if (m_localDrag) {
        updatePointDrag(toScene(event->position()));
        finishPointDrag(true);
        event->accept();
        return;
    }
    const QPointF end = snap(toScene(event->position()));
    if (m_dragging && m_moved && m_tool=="select" && (m_rx || m_ry || m_geometryHandle>=0)) {
        m_cursor=end;
        updateTransform(event->modifiers());
    }
    if (m_marquee && m_moved) {
        QVector<QString> ids;
        const QRectF area = QRectF(m_press,end).normalized();
        for (const auto &item : m_backend->document().items)
            if (area.intersects(item.selectionBounds())) ids.append(item.id);
        m_backend->document().setSelection(ids);
        m_backend->touch();
    }
    m_marquee = false;
    m_original.clear();
    const bool wasDragging = m_dragging;
    m_dragging = false;
    emit draggingChanged();
    if (m_dragSnapshotTaken && m_backend) {
        m_backend->document().pushState();
        m_backend->touch();
        m_dragSnapshotTaken = false;
    }

    if (wasDragging && pathTool()) {
        const bool swept = QLineF(m_press, end).length() > 2 * unitsPerPixel();
        m_cursor = end;
        auto points = pointsThrough(end,swept);
        if (m_tool == "arc" && points.size() > m_pending.size() && points.size() >= 3 &&
            points.size()%2 == 1 && Item::circularArc(points.at(points.size()-3),points.at(points.size()-2),points.last()).isEmpty()) {
            m_backend->setHint(QStringLiteral("圆弧需要三个不同且不共线的点"));
        } else {
            if (m_tool == "cubic" && points.size()>m_pending.size())
                m_handles.append(swept ? end-m_press : QPointF());
            m_pending = std::move(points);
            emit pendingPathChanged(m_pending.size());
        }
        m_moved = false;
        update();
        event->accept();
        return;
    }

    if (m_tool == QLatin1String("select")) {
        m_moved = false;
        event->accept();
        return;
    }

    if (m_tool == QLatin1String("cut") && m_moved) {
        m_backend->command(QVariantMap{{QStringLiteral("op"), QStringLiteral("cut")},
                                       {QStringLiteral("x1"), m_press.x()},
                                       {QStringLiteral("y1"), m_press.y()},
                                       {QStringLiteral("x2"), end.x()},
                                       {QStringLiteral("y2"), end.y()}});
        m_moved = false;
        m_press = end;
        update();
        emit interactionFinished();
        event->accept();
        return;
    }

    if (!wasDragging) {
        event->accept();
        return;
    }

    if (m_tool == "place" && !m_pendingSymbol.isEmpty() && contains(event->position())) {
        m_backend->addDrawnItem(componentAt(end));
        m_lastPlacement = end;
        m_cursor = end;
    } else if (const auto item = dragItem(end)) {
        m_backend->addDrawnItem(*item);
    }
    m_moved = false;
    m_press = end;
    update();
    emit interactionFinished();
    event->accept();
}

void BoardItem::hoverMoveEvent(QHoverEvent *event)
{
    m_pointerOnBoard = true;
    m_cursor = snap(toScene(event->position()));
    if (m_tool=="place" || !m_pending.isEmpty()) update();
    QQuickPaintedItem::hoverMoveEvent(event);
}

void BoardItem::hoverLeaveEvent(QHoverEvent *event)
{
    m_pointerOnBoard = false;
    if (m_tool == "place" || !m_pending.isEmpty())
        update();
    QQuickPaintedItem::hoverLeaveEvent(event);
}

} // namespace trace
