#include "geometry/array.h"
#include "geometry/boolean.h"
#include "tools/pathsession.h"
#include "tools/selectiondrag.h"
#include "rendering/artwork.h"
#include "qmlapi/boarditem.h"

#include <QDebug>
#include <QScopeGuard>
#include <QGuiApplication>
#include <QStyleHints>
#include <QMouseEvent>
#include <QPainter>
#include <QtMath>

#include "qmlapi/backend.h"
#include "services/formula.h"
#include "services/library.h"

namespace trace {

BoardItem::BoardItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAcceptHoverEvents(true);
    connect(this,&BoardItem::draggingChanged,this,[this] {
        if (!m_dragging) m_input={};
        emit measurementsChanged();
    });
    connect(this,&BoardItem::gridDisplayChanged,this,[this] { update(); });
    connect(this,&BoardItem::cursorOptionsChanged,this,[this] {
        m_mods.setFlag(Qt::ShiftModifier,m_cursorOptions.value("shift").toBool());
        refreshCursor();
        if (m_snapHit) update();
    });
    for (auto signal : {&BoardItem::toolChanged,&BoardItem::fineTuneChanged,
                        &BoardItem::snapEnabledChanged,
                        &BoardItem::viewChanged})
        connect(this,signal,this,&BoardItem::refreshCursor);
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
    m_booleanPreview.reset();
    m_renderBounds.clear();
    if (m_backend) {
        connect(m_backend,&Backend::pathsResolved,this,[this]{
            cancelPending();
            emit drawingFinished();
        });
        connect(m_backend,&Backend::changed,this,[this] {
            m_booleanPreview.reset();
            if (!dragging()) {
                m_targetsReady=false;
                if (m_pointerOnBoard) refreshCursor();
            }
            if (m_backend->selectionChangeOnly()) { update(); return; }
            if (m_backend->dragPreviewActive() && !m_renderBounds.isEmpty()) {
                const auto &doc=m_backend->document();
                if (doc.items.size()!=m_renderBounds.size()) m_renderBounds.clear();
                else for (const auto &original:m_original) {
                    if (const auto *item=doc.find(original.id))
                        m_renderBounds[item-doc.items.constData()]=item->sceneBounds().adjusted(-2,-2,2,2);
                }
            } else m_renderBounds.clear();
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
    refreshCursor();
    emit backendChanged();
    update();
}

void BoardItem::setTool(const QString &tool)
{
    if (m_tool == tool)
        return;
    commitPendingPath();
    m_snapHit.reset();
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

void BoardItem::suspendPath()
{
    // Released anchors have already been stored under the outgoing board ID.
    m_pending.clear();
    cancelPending();
}

void BoardItem::restorePath()
{
    const auto path=m_backend->activePath();
    if (path.anchors.isEmpty()) return;
    emit resumeTool(path.tool);
    m_handles=path.handles;
    m_pending=path.anchors;
    m_pointerOnBoard=false;
    emit pendingPathChanged(m_pending.size());
    update();
}

void BoardItem::cancelPending()
{
    finishPointDrag(false);
    if (m_dragSnapshotTaken && m_backend) {
        m_backend->finishPreview(false);
    }
    m_targetsReady=false;
    m_snapHit.reset();
    m_guideLines.clear();
    m_guideLabels.clear();
    m_original.clear();
    m_dragSnapshotTaken = m_marquee = false;
    if (m_backend && !m_pending.isEmpty()) m_backend->recordPath({});
    m_pending.clear();
    m_handles.clear();
    m_dragging = false;
    emit draggingChanged();
    m_moved = false;
    emit pendingPathChanged(0);
    refreshCursor();
    update();
}

void BoardItem::setFineTune(bool value)
{
    if (value==m_fineTune) return;
    if (!pathTool()) cancelPending();
    m_fineTune=value;
    if (m_backend) m_backend->clearPartSelection();
    emit fineTuneChanged();
    update();
}

Item BoardItem::componentAt(QPointF p) const
{
    auto item=DrawingTools::component(m_pendingSymbol,m_polygonSides,p);
    if (m_dragging && m_moved && m_tool=="place") {
        const auto m=metrics();
        if (m.kind==Precision::Radius) {
            item.w=item.h=2*m.value(0);
            item.pos=m_press-QPointF(item.w/2,item.h/2);
        } else if (m.kind==Precision::Side || m.kind==Precision::Box) {
            const QRectF box=QRectF(m_press,m.end()).normalized();
            if (!box.isEmpty()) {
                item.w=box.width();item.h=box.height();item.pos=box.topLeft();
            }
        }
    }
    return item;
}

std::optional<Item> BoardItem::dragItem(QPointF end) const
{
    return DrawingTools::drag(m_tool,m_press,end,unitsPerPixel());
}

bool BoardItem::pathTool() const { return DrawingTools::isPath(m_tool); }
bool BoardItem::drawingTool() const { return DrawingTools::isDrawing(m_tool); }

std::optional<Item> BoardItem::pathItem(const QPolygonF &points) const
{
    return PathSession{m_tool,points,m_handles}.geometry();
}

void BoardItem::commitPendingPath()
{
    // Only released anchors belong to the path. Never commit the hover preview.
    const auto item = m_backend && pathTool() ? pathItem(m_pending) : std::nullopt;
    cancelPending();
    if (item) {
        m_backend->addDrawnItem(*item);
        emit interactionFinished();
    }
}

void BoardItem::finishPendingPath()
{
    if (!drawingTool()) return;
    commitPendingPath();
    setPendingSymbol("");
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
    m_snapHit.reset();
    m_targetsReady=false;
    update();
    emit snapEnabledChanged();
}

namespace {
constexpr double handleReach=8;
QRectF selectionFrame(const Document &document,const Item *item,double unit)
{
    if (item && !item->clip.isEmpty()) return item->fragmentDimensions();
    // Keep the middle resize handles clear of a horizontal or vertical line.
    const auto pad=(item && item->isLinework() ? 10 : 5)*unit;
    return document.selectionBounds().adjusted(-pad,-pad,pad,pad);
}

const QPoint handleSides[]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0}};

QVector<QPointF> boxHandles(const QRectF &box)
{
    return {box.topLeft(),{box.center().x(),box.top()},{box.right(),box.top()},
            {box.right(),box.center().y()},box.bottomRight(),{box.center().x(),box.bottom()},
            box.bottomLeft(),{box.left(),box.center().y()}};
}

}

BoardItem::HandleHit BoardItem::transformAt(QPointF point) const
{
    HandleHit hit;
    auto &document=m_backend->document();
    if (document.separateCutFrames()) {
        // Resolve nearby handles by distance, preferring the front layer on ties.
        double nearest=handleReach*unitsPerPixel();
        QString picked;
        int index=0;
        for (auto it=document.items.crbegin();it!=document.items.crend();++it) {
            if (!it->selected) continue;
            const auto handles=boxHandles(it->fragmentDimensions());
            for (int i=0;i<handles.size();++i) {
                const auto distance=QLineF(point,handles[i]).length();
                if (distance>=nearest) continue;
                nearest=distance;
                picked=it->id;
                index=i;
            }
        }
        if (picked.isEmpty()) return {};
        hit.piece=picked;
        const auto *piece=document.find(picked);
        hit.box=piece->fragmentDimensions();
        hit.center=piece->geometryCenter();
        hit.x=handleSides[index].x();
        hit.y=handleSides[index].y();
        return hit;
    }
    const auto *item=document.selection.size()==1 ? document.find(*document.selection.cbegin()) : nullptr;
    if (document.selection.isEmpty()) return {};
    if (m_fineTune && item) {
        auto geometry=*item;
        if (geometry.ensureEdges()) return {};
    }
    const double unit=unitsPerPixel();
    const auto box=document.selectionBounds();
    const auto frame=selectionFrame(document,item,unit);
    const auto path=item && item->clip.isEmpty() ? item->scenePath() : QPainterPath{};
    hit.box=item && !item->clip.isEmpty() ? frame : (path.isEmpty() ? box : path.boundingRect());
    hit.center=item ? item->geometryCenter() : box.center();
    double nearest=handleReach*unit;
    if (!m_fineTune && item) {
        const auto rods=item->geometryHandles();
        for (int i=0;i<rods.size();++i) {
            const double distance=QLineF(rods.at(i),point).length();
            if (distance<=nearest && QLineF(hit.center,rods.at(i)).length()>1e-6) {
                hit.rod=i;
                nearest=distance;
            }
        }
    }
    const auto handles=boxHandles(frame);
    for (int i=0;i<handles.size();++i) {
        const double distance=QLineF(handles.at(i),point).length();
        if (distance>=nearest) continue;
        nearest=distance;
        hit.rod=-1;
        hit.x=handleSides[i].x();
        hit.y=handleSides[i].y();
    }
    return hit;
}

void BoardItem::applySelectionDrag(Qt::KeyboardModifiers modifiers)
{
    const SelectionDrag drag{m_original,m_box,m_transformCenter,m_geometryHandle,m_rx,m_ry,m_locked};
    m_backend->previewDrag(drag,m_cursor-m_press,modifiers.testFlag(Qt::ControlModifier),
                           modifiers.testFlag(Qt::ShiftModifier));
}

double BoardItem::unitsPerPixel() const
{
    return 1/m_viewScale;
}

void BoardItem::beginPointDrag(const Item &item,QPointF pivot,QPointF click)
{
    emit geometryPressed();
    m_pointDragOriginal=item;
    m_pointDragOrigin=m_pointDragLast=pivot;
    m_pointPointer=m_pointDragClick=click;
    m_endpointPivot.reset();
    if (!m_curveHandle && (item.kind==Kind::Path || item.kind==Kind::Arrow || item.kind==Kind::Curve)) {
        auto geometry=item;
        const int node=m_backend->selectedPart().node;
        if (node>=0 && geometry.ensureEdges()) {
            // An open endpoint has just one incident segment.
            int neighbour=-1;
            for (const auto &edge : std::as_const(geometry.edges)) {
                if (edge.from!=node && edge.to!=node) continue;
                if (neighbour>=0) { neighbour=-1; break; }
                neighbour=edge.from==node ? edge.to : edge.from;
            }
            if (neighbour>=0) {
                const auto fixed=item.localToScene().map(geometry.nodes.at(neighbour));
                if (QLineF(fixed,pivot).length()>1e-8) m_endpointPivot=fixed;
            }
        }
    }
    m_pointDragChanged=false;
    m_localDrag=true;
    emit draggingChanged();
}

void BoardItem::setEndpointShift(bool held)
{
    if (endpointDrag()) {
        updatePointDrag(m_pointPointer,held);
        m_mods.setFlag(Qt::ShiftModifier,held);
        refreshCursor();
    }
}

void BoardItem::updatePointDrag(QPointF scenePoint, bool shift)
{
    if (!m_localDrag || !m_backend || m_backend->selectedPart().id!=m_pointDragOriginal.id) return;
    m_pointPointer=scenePoint;
    if (!m_pointDragChanged && QLineF(scenePoint,m_pointDragClick).length()<0.5*unitsPerPixel()) return;
    auto point=m_pointDragOrigin+scenePoint-m_pointDragClick;
    if (shift && m_endpointPivot) {
        const auto axis=m_pointDragOrigin-*m_endpointPivot;
        // Lock the direction, not the pointer's projection. Moving across
        // the perpendicular must not collapse a line or flip its endpoints.
        const double oldLength=QLineF(*m_endpointPivot,m_pointDragOrigin).length();
        const double minimum=qMin(oldLength,12*unitsPerPixel());
        const double length=qMax(minimum,QLineF(*m_endpointPivot,point).length());
        point=*m_endpointPivot+axis*(length/oldLength);
        m_snapHit.reset();
        m_guideLines.clear();
        m_guideLabels.clear();
        update();
    } else {
        point=snap(point);
    }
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
    if (!m_fineTune && m_backend) m_backend->clearPartSelection();
    m_guideLabels.clear();
    update();
    m_curveHandle=0;
    emit draggingChanged();
    if (!m_backend || !m_pointDragChanged) return;
    m_pointDragChanged=false;
    if (commit && QLineF(m_pointDragOrigin,m_pointDragLast).length()>1e-7) {
        m_backend->commitPartPreview();
    } else {
        m_backend->finishPreview(false);
    }
}

void BoardItem::mouseUngrabEvent()
{
    m_rightPress.reset();
    if (m_input.released) return;
    if (m_dragging && pathTool()) {
        m_dragging=m_moved=false;
        m_pointerOnBoard=false;
        emit draggingChanged();
        update();
    } else if (m_dragging) {
        cancelPending();
    }
    finishPointDrag(false);
    refreshCursor();
    QQuickPaintedItem::mouseUngrabEvent();
}

void BoardItem::previewLocal(const QString &name,QPointF point)
{
    if (name!=m_localName) {
        m_localName=name;
        m_localSample.reset();
        m_localBounds.clear();
        if (!name.isEmpty()) {
            // Keep a detached, origin-centred sample only for this placement session.
            const auto result=libraryCommand(m_localSample.emplace(),
                {{"op","library"},{"action","place"},{"name",name},{"x",0},{"y",0}});
            if (!result.value("ok").toBool()) {
                m_localSample.reset();
                update();
                if (m_backend) m_backend->reportProjectMessage(result.value("error").toString());
                return;
            }
            m_localBounds.reserve(m_localSample->items.size());
            for (const auto &item:std::as_const(m_localSample->items))
                m_localBounds.append(item.sceneBounds().adjusted(-2,-2,2,2));
        }
    } else if (!m_localSample || m_localPoint==point) return;
    m_localPoint=point;
    update();
}

QString BoardItem::previewBoolean(const QString &mode)
{
    m_booleanPreview.reset();
    update();
    if (mode.isEmpty() || !m_backend) return {};
    auto candidate=m_backend->document();
    const auto error=booleanSelection(candidate,mode);
    if (error.isEmpty()) m_booleanPreview=std::move(candidate);
    return error;
}

bool BoardItem::previewArray(const QVariantMap &request)
{
    m_arrayTransforms.clear();
    if(m_backend && !request.isEmpty())
        arrayTransforms(m_backend->document(),request,m_arrayTransforms);
    update();
    return m_backend && request.value("count").toInt()>1 && !m_arrayTransforms.isEmpty() &&
           arrayOverlaps(m_backend->document(),m_arrayTransforms);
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
    if (m_exportPreview) {
        painter->save();
        painter->translate(m_viewOrigin);
        painter->scale(m_viewScale,m_viewScale);
        ArtworkRenderer::paint(document,painter,visible,m_renderBounds);
        painter->restore();
        return;
    }
    painter->save();
    if (m_showGrid) {
        // Thin out dense lines in powers of two, preserving the snap lattice.
        double step=qMax(1,m_gridStep)*m_viewScale;
        if (step>0 && qIsFinite(step)) {
            while (step<7) step*=2;
            auto grid=overlay("originGuide");
            grid.setAlphaF(0.24);
            painter->setPen(QPen(grid,1));
            const auto start=[step](double origin) {
                return origin-std::floor(origin/step)*step;
            };
            for (double x=start(m_viewOrigin.x());x<width();x+=step)
                painter->drawLine(QPointF(x,0),QPointF(x,height()));
            for (double y=start(m_viewOrigin.y());y<height();y+=step)
                painter->drawLine(QPointF(0,y),QPointF(width(),y));
        }
    }
    // Draw the scene origin behind artwork in viewport coordinates.
    constexpr QPointF directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    constexpr int dashCount = 4;
    constexpr qreal firstDash = 4;
    constexpr qreal dashLength = 3;
    constexpr qreal dashSpacing = 5;
    painter->setPen(QPen(overlay("originGuide"), 1, Qt::SolidLine, Qt::FlatCap));
    for (const QPointF &direction : directions) {
        for (int dash = 0; dash < dashCount; ++dash) {
            const qreal start = firstDash + dash * dashSpacing;
            painter->drawLine(m_viewOrigin + direction * start,
                              m_viewOrigin + direction * (start + dashLength));
        }
    }
    painter->setPen(Qt::NoPen);
    painter->setBrush(overlay("selectionOutline"));
    painter->drawEllipse(m_viewOrigin, 1.5, 1.5);
    painter->restore();

    painter->save();
    painter->translate(m_viewOrigin);
    painter->scale(m_viewScale,m_viewScale);
    painter->setClipRect(visible,Qt::IntersectClip);
    if (m_booleanPreview) {
        QVector<QRectF> bounds;
        for (const auto &item:m_booleanPreview->items) bounds.append(item.sceneBounds().adjusted(-2,-2,2,2));
        ArtworkRenderer::paint(*m_booleanPreview,painter,visible,bounds);
        const auto ink=overlay("selectionOutline");
        auto wash=ink;
        wash.setAlphaF(0.22);
        QPen resultPen(ink,1);
        resultPen.setCosmetic(true);
        painter->setPen(resultPen);
        painter->setBrush(wash);
        for (const auto &item:m_booleanPreview->items)
            if (item.selected) painter->drawPath(item.scenePath());
        resultPen.setStyle(Qt::DashLine);
        resultPen.setColor(overlay("controlAlternate"));
        painter->setPen(resultPen);
        painter->setBrush(Qt::NoBrush);
        for (const auto &item:document.items)
            if (item.selected) painter->drawPath(item.scenePath());
        painter->restore();
        return;
    }
    if (m_renderBounds.size()!=document.items.size()) {
        m_renderBounds.clear();
        m_renderBounds.reserve(document.items.size());
        for (const auto &item:document.items)
            m_renderBounds.append(item.sceneBounds().adjusted(-2,-2,2,2));
    }
    const bool cutting=m_dragging && !m_marquee && m_moved && CutGesture::matches(m_tool);
    const CutGesture cut{m_press,m_cursor,unitsPerPixel(),m_tool=="cutBordered"};
    const auto preview=cutting && cut.valid()
        ? document.cutPreview(cut.start,cut.end,cut.gap(),cut.bordered) : Document::CutPieces{};
    ArtworkRenderer::paint(document,painter,visible,m_renderBounds,preview);
    if (m_localSample) {
        painter->save();
        painter->translate(m_localPoint);
        painter->setOpacity(0.65);
        ArtworkRenderer::paint(*m_localSample,painter,visible.translated(-m_localPoint),m_localBounds);
        painter->restore();
    }
    if (!m_arrayTransforms.isEmpty() && !document.selection.isEmpty()) {
        // Keep the overlay bounded for large arrays and dense paths.
        constexpr int maxElements=50000;
        QPainterPath outline;
        if(document.selection.size()*m_arrayTransforms.size()<=1000) {
            for(const auto &item:document.items) if(item.selected) {
                const auto path=item.scenePath();
                if(!item.clip.isEmpty() || (outline.elementCount()+path.elementCount())*m_arrayTransforms.size()>maxElements) {
                    outline={};
                    break;
                }
                outline.addPath(path);
            }
        }
        if(outline.isEmpty()) outline.addRect(document.selectionBounds());
        painter->save();
        QPen ghost(overlay("pathPreview"),1,Qt::DashLine);
        ghost.setCosmetic(true);
        painter->setPen(ghost);
        painter->setBrush(Qt::NoBrush);
        for(const auto &tr:m_arrayTransforms) painter->drawPath(tr.map(outline));
        painter->restore();
    }
    if (!cutting && !document.selection.isEmpty()) {
        const auto part=m_fineTune ? m_backend->selectedPart() : Backend::PartSelection{};
        const auto id=document.selection.size()==1?*document.selection.cbegin():QString{};
        const auto *target=document.find(id);
        auto geometry=target?*target:Item{};
        const bool hasEdges=m_fineTune && target && geometry.ensureEdges();
        const auto map=geometry.localToScene();
        const double unit=unitsPerPixel();
        const double pad=2*unit;
        QPen border(overlay("selectionOutline"),1,Qt::DashLine,Qt::FlatCap,Qt::RoundJoin);
        border.setCosmetic(true);
        border.setDashPattern({2,2});
        QPen handle(overlay("selectionOutline"),1);
        handle.setCosmetic(true);
        auto square=[&](QPointF p,bool active=false) {
            const double side=(active?11:9)*unit;
            painter->setPen(handle);
            painter->setBrush(active?overlay("selectionActive"):overlay("selectionHandle"));
            painter->drawRect(QRectF(p.x()-side/2,p.y()-side/2,side,side));
        };
        auto circleHandle = [&](QPointF point) {
            painter->setPen(handle);
            painter->setBrush(overlay("selectionHandle"));
            painter->drawEllipse(point,4.5*unit,4.5*unit);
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
            auto drawFrame=[&](const QRectF &box) {
                painter->setPen(border);
                painter->setBrush(Qt::NoBrush);
                painter->drawRect(box);
                for (const auto &p:boxHandles(box)) square(p);
            };
            if (document.separateCutFrames()) {
                int index=0;
                for (const auto &piece:document.items) {
                    if (!piece.selected) continue;
                    const QColor ink(index++ % 2 ? overlay("controlAlternate") : overlay("selectionOutline"));
                    border.setColor(ink);
                    handle.setColor(ink);
                    drawFrame(piece.fragmentDimensions());
                }
            } else drawFrame(selectionFrame(document,target,unit));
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
        painter->setBrush(overlay("geometryCenter"));
        for (const auto &id:document.selection) {
            const auto *item=document.find(id);
            if (!item || !document.isVisible(*item)) continue;
            const auto center=item->geometryCenter();
            if (visible.contains(center)) painter->drawEllipse(center,radius,radius);
        }
    }

    if (m_input.field>=0) {
        painter->save();
        painter->setPen(QPen(overlay("pathPreview"),unitsPerPixel(),Qt::DashLine));
        painter->drawLine(m_input.origin,m_input.freeEnd);
        painter->restore();
    }
    if (m_dragging && m_moved && m_marquee) {
        QPen pen(overlay("pathPreview"), 1.5);
        pen.setDashPattern({4, 3});
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(QRectF(m_press, m_cursor).normalized());
    } else if (cutting) {
        const QColor color(preview.isEmpty() ? overlay("invalidCut") : overlay("selectionOutline"));
        QPen guide(color,1,Qt::DashLine);
        guide.setCosmetic(true);
        painter->setPen(guide);
        const QLineF line(m_press,m_cursor);
        if (!line.isNull()) {
            const auto direction=(m_cursor-m_press)/line.length();
            const double extent=QLineF(visible.topLeft(),visible.bottomRight()).length();
            painter->drawLine(m_press-direction*extent,m_press+direction*extent);
        }
        guide.setStyle(Qt::SolidLine);
        guide.setWidthF(1.5);
        painter->setPen(guide);
        painter->drawLine(m_press,m_cursor);
        painter->setBrush(overlay("cutHandle"));
        for (auto point : {m_press,m_cursor})
            painter->drawEllipse(point,3*unitsPerPixel(),3*unitsPerPixel());
    } else if (pathTool()) {
        const bool sweeping = m_dragging && QLineF(m_press, m_cursor).length() > 2 * unitsPerPixel();
        const PathSession current{m_tool,QPolygonF(m_pending),m_handles};
        const auto next=m_dragging || (m_pointerOnBoard && !m_pending.isEmpty())
            ? current.advanced(m_press,m_cursor,sweeping,unitsPerPixel()) : std::optional{current};
        const auto item=next ? next->geometry() : current.geometry();
        if (item) ArtworkRenderer::paintItem(painter,*item);
        if (m_tool == "cubic" && sweeping) {
            QPen pen(overlay("pathPreview"),1);
            pen.setCosmetic(true);
            painter->setPen(pen);
            painter->setBrush(Qt::NoBrush);
            const QPointF other = 2*m_press-m_cursor;
            painter->drawLine(other,m_cursor);
            const double radius = 4 * unitsPerPixel();
            painter->drawEllipse(other,radius,radius);
            painter->drawEllipse(m_cursor,radius,radius);
        }
    } else if (m_dragging) {
        if (const auto item = dragItem(m_cursor))
            ArtworkRenderer::paintItem(painter,*item);
    }

    if (m_tool == "place" && !m_pendingSymbol.isEmpty() &&
        (m_dragging || (m_pointerOnBoard && m_lastPlacement != m_cursor)))
        ArtworkRenderer::paintItem(painter,componentAt(m_cursor));

    if (!m_pending.isEmpty()) {
        QPen pen(overlay("pathPreview"), 1);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        const double radius = 4 * unitsPerPixel();
        for (int i=0; i<m_pending.size(); ++i) {
            const QPointF point = m_pending.at(i);
            const bool guide = (m_tool == "curve" || m_tool == "arc") && i%2 == 1;
            if (guide) painter->drawEllipse(point,radius,radius);
            else painter->drawRect(QRectF(point-QPointF(radius,radius),QSizeF(2*radius,2*radius)));
        }
    }
    painter->restore();
    if (m_guides && (dragging() || (m_pointerOnBoard && (m_tool=="place" || !m_pending.isEmpty()))))
        paintGuides(painter);
    if (m_snapHit && m_snap && m_points && m_cursorOptions.value("markers",true).toBool() &&
        (dragging() || (m_pointerOnBoard && (m_tool=="place" || !m_pending.isEmpty()))))
        paintSnapMarker(painter);
}

BoardItem::PartHit BoardItem::partAt(QPointF point,Qt::KeyboardModifiers mods,bool endpointsOnly) const
{
    const auto &document=m_backend->document();
    // A selected two-ended line can be adjusted directly in either edit mode.
    if (!m_fineTune && document.selection.size()==1) {
        const auto *selected=document.find(*document.selection.cbegin());
        if (selected && (selected->kind==Kind::Path || selected->kind==Kind::Arrow) &&
            selected->shape.isEmpty() && selected->clip.isEmpty() && document.isEditable(*selected)) {
            const auto original=*selected;
            auto geometry=original;
            if (geometry.ensureEdges() && geometry.nodes.size()==2 && geometry.edges.size()==1) {
                const auto map=geometry.localToScene();
                const int i=QLineF(map.map(geometry.nodes[0]),point).length()<=
                            QLineF(map.map(geometry.nodes[1]),point).length() ? 0 : 1;
                const auto pos=map.map(geometry.nodes[i]);
                if (QLineF(pos,point).length()<=handleReach*unitsPerPixel())
                    return {geometry.id,pos,i,-1,0,pos-map.map(geometry.nodes[1-i])};
            }
        }
    }
    if (endpointsOnly) return {};
    if (m_fineTune && !(mods & Qt::AltModifier)) {
        const double tolerance=handleReach*unitsPerPixel();
        int handle=0;
        const auto part=m_backend->selectedPart();
        const bool shift=mods.testFlag(Qt::ShiftModifier);
        if (const auto *target=document.find(part.id);!shift && target && target->selected) {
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
                        handle = 1;
                    else if (second && edge.c2!=geometry.nodes.at(edge.to) && QLineF(p2,point).length()<=tolerance)
                        handle = 2;
                    if (handle) return {target->id,handle==1?p1:p2,-1,index,handle,{}};
                }
            }
        }


        for (auto it=document.items.crbegin();it!=document.items.crend();++it) {
            const auto &item=*it;
            if (!document.isEditable(item)) continue;
            const double edgeReach=item.isLinework() ? item.lineHitRadius(unitsPerPixel()) : 6*unitsPerPixel();
            const auto padding=qMax(edgeReach,tolerance);
            if (m_renderBounds.size()==document.items.size() &&
                !m_renderBounds.at(&item-document.items.constData()).adjusted(-padding,-padding,padding,padding).contains(point)) continue;
            const auto bounds=item.selectionBounds().adjusted(-padding,-padding,padding,padding);
            if (!bounds.contains(point)) continue;
            const auto map=item.localToScene();
            if (!item.clip.isEmpty() && !QPolygonF(item.clip).containsPoint(map.inverted().map(point),Qt::OddEvenFill)) continue;
            auto geometry=item;
            if (geometry.ensureEdges()) {
                int closest=-1;
                double nearest=tolerance;
                for (int i=0;i<geometry.nodes.size();++i) {
                    const auto distance=QLineF(map.map(geometry.nodes[i]),point).length();
                    if (distance<=nearest) { closest=i; nearest=distance; }
                }
                if (closest>=0 && (!shift || (item.selected && item.isLinework()))) {
                    return {item.id,map.map(geometry.nodes.at(closest)),closest,-1,0,{}};
                }
                if (shift) continue;
                QPainterPathStroker hit;
                hit.setWidth(2*edgeReach);
                for (int i=0;i<geometry.edges.size();++i) {
                    if (!hit.createStroke(map.map(geometry.edgePath(geometry.edges[i]))).contains(point)) continue;
                    return {item.id,point,-1,i,0,{}};
                }
            }
            if (Document::hitsItem(item,point,4*unitsPerPixel())) break;
        }
    }
    return {};
}

void BoardItem::mousePressEvent(QMouseEvent *event)
{
    if (m_input.released) {
        if (m_input.field<0 && event->button()==Qt::LeftButton)
            finishGesture(snap(toScene(event->position()),event->modifiers()),event->modifiers(),true);
        event->accept();
        return;
    }
    trackCursor(event);
    const auto refresh=qScopeGuard([this]{refreshCursor();});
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
    m_targetsReady=false;
    m_snapHit.reset();
    m_guideLines.clear();
    m_guideLabels.clear();
    m_rawPress=m_press=toScene(event->position());
    m_extendSelection=CutGesture::matches(m_tool) && event->modifiers().testFlag(Qt::ShiftModifier);
    m_marquee=CutGesture::matches(m_tool) && (m_extendSelection || !m_backend->hasCutTarget());
    if (drawingTool() && !m_marquee) m_press=snap(m_press);
    m_cursor = m_press;
    m_moved = false;

    const Document &document = m_backend->document();

    m_rx=m_ry=0;
    m_geometryHandle=-1;
    HandleHit handle;
    if (m_tool=="select") {
        auto part=partAt(m_press,event->modifiers(),true);
        if (part.id.isEmpty()) handle=transformAt(m_press);
        if (!handle && m_fineTune) part=partAt(m_press,event->modifiers(),false);
        if (!part.id.isEmpty()) {
            Item original=*document.find(part.id);
            m_curveHandle=part.tangent;
            if (part.tangent) m_handleEdge=part.edge;
            else m_backend->selectPart(part.id,part.edge,part.node);
            if (part.node>=0 || part.tangent) beginPointDrag(original,part.position,m_press);
            else {
                original.selected=true;
                emit geometryPressed();
                m_original={original};
                m_marquee=false;
                m_dragging=true;
                emit draggingChanged();
            }
            event->accept();
            return;
        }
        if (handle) {
            if (!handle.piece.isEmpty()) m_backend->selectCanvasItems({handle.piece});
            m_box=handle.box;
            m_transformCenter=handle.center;
            m_geometryHandle=handle.rod;
            m_rx=handle.x;
            m_ry=handle.y;
        }
    }
    const bool onObjectHandle=bool(handle);
    if (m_tool=="select") m_backend->clearPartSelection();
    if (m_tool == QLatin1String("select")) {
        m_original.clear();
        m_marquee = false;
        const QPointF raw = toScene(event->position());
        const QVector<QString> hits = document.hitTestAll(raw, 4*unitsPerPixel());
        if (onObjectHandle || !hits.isEmpty()) emit geometryPressed();
        if (onObjectHandle) {
            m_dragging = true;
            emit draggingChanged();
        } else
        if (event->modifiers() & Qt::ShiftModifier) {
            if (!hits.isEmpty()) m_backend->selectCanvasTarget(hits.first(),true);
        } else if (!hits.isEmpty()) {
            m_backend->selectCanvasTarget(hits.first());
            m_dragging = true;
            emit draggingChanged();
        } else {
            m_backend->selectCanvasItems({});
            m_marquee = m_dragging = true;
            emit draggingChanged();
        }
        for (const auto &item : document.items)
            if (item.selected) m_original.append(item);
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

Precision BoardItem::metrics() const
{
    if (m_input.field>=0) return m_input;
    Precision m;
    if (!m_dragging || m_marquee || m_localDrag ||
        (m_tool=="select" && (m_rx || m_ry || m_geometryHandle>=0 || m_original.isEmpty()))) return m;
    m.kind=CutGesture::matches(m_tool) ? Precision::Cut : Precision::classify(m_tool,m_pendingSymbol);
    m.origin=m_tool=="pen" && !m_pending.isEmpty() ? m_pending.last() : m_press;
    m.freeEnd=m_cursor;
    return m;
}

QVariantList BoardItem::measurements() const
{
    const auto m=metrics();
    QVariantList out;
    if(m.kind==Precision::None || (!m_moved && m.field<0)) return out;
    for(int i=0;i<m.count();++i) {
        const bool current=i==m.field;
        auto number=QString::number(m.value(i),'f',2);
        while(number.endsWith('0')) number.chop(1);
        if(number.endsWith('.')) number.chop(1);
        if(number=="-0") number="0";
        if(current && !m.buffer.isEmpty()) number=m.buffer;
        out.append(QVariantMap{{"released",m.released},{"active",current},{"locked",!current && m.fixed[i].has_value()},
            {"text",m.label(i)+" "+number+(m.angle(i)?"°":" px")}});
    }
    return out;
}

bool BoardItem::precisionKey(int key,bool backwards)
{
    auto &m=m_input;
    const bool number=(key>=Qt::Key_0 && key<=Qt::Key_9) || key==Qt::Key_Period || key==Qt::Key_Minus;
    if(m.field<0) {
        if(!number || !m_moved || metrics().kind==Precision::None) return false;
        const bool released=m.released;
        m=metrics();
        m.released=released;
        if(key==Qt::Key_Minus && m.kind!=Precision::Move && m.kind!=Precision::Cut) {m={};return false;}
        m.field=0;
    }
    if(key==Qt::Key_Escape) {
        m_cursor=m.freeEnd;
        const bool released=m.released;
        m={};
        m.released=released;
    } else if(key==Qt::Key_Return || key==Qt::Key_Enter) {
        if(!m.valid()) {
            m_backend->setHint("请检查参数，长度和尺寸应大于零");
            return true;
        }
        const auto target=m.end();
        if ((m.kind==Precision::Line || m.kind==Precision::Box || m.kind==Precision::Ellipse)
            && m_tool!="place" && m_tool!="pen" && !dragItem(target)) {
            m_backend->setHint("尺寸过小，请放大视图或增加尺寸");return true;
        }
        finishGesture(target,Qt::NoModifier,true);
        return true;
    } else if(key==Qt::Key_Tab || key==Qt::Key_Backtab) {
        if(!m.buffer.isEmpty() && !m.fixed[m.field]) return true;
        m.fixed[m.field]=m.value(m.field);
        m.field=(m.field+(backwards?-1:1)+m.count())%m.count();
        m.buffer.clear();
    } else if(number || key==Qt::Key_Backspace) m.type(key);
    else return true;
    if(m.field>=0) {
        m_cursor=m.end();
        m_snapHit.reset();m_guideLabels.clear();
    }
    if(m_tool=="select") applySelectionDrag(Qt::NoModifier);
    emit measurementsChanged();update();
    return true;
}

void BoardItem::mouseMoveEvent(QMouseEvent *event)
{
    trackCursor(event);
    const auto refresh=qScopeGuard([this]{refreshCursor();});
    if (!m_backend) {
        QQuickPaintedItem::mouseMoveEvent(event);
        return;
    }
    if (m_rightPress && QLineF(*m_rightPress, event->position()).length() >
            QGuiApplication::styleHints()->startDragDistance())
        m_rightPress.reset();
    if (!(event->buttons() & Qt::LeftButton) && (event->buttons() & Qt::RightButton))
        return;
    if (m_localDrag) {
        updatePointDrag(toScene(event->position()),event->modifiers().testFlag(Qt::ShiftModifier));
        event->accept();
        return;
    }
    if(m_input.field>=0) {event->accept();return;}
    const auto raw=toScene(event->position());
    m_cursor=snap(raw,event->modifiers());
    if (!m_dragging) {
        if (m_tool=="place" || !m_pending.isEmpty()) update();
        return;
    }
    if (!m_moved && QLineF(CutGesture::matches(m_tool) ? m_rawPress : m_press, raw).length() > 2*unitsPerPixel())
        m_moved = true;

    emit measurementsChanged();
    if (m_tool == QLatin1String("select") && m_moved) {
        if (m_marquee) { update(); return; }
        applySelectionDrag(event->modifiers());
        m_dragSnapshotTaken = true;
    }
    update();
    event->accept();
}

void BoardItem::selectToolTarget()
{
    bool blocked=false;
    if (const auto *hit=pointerTarget(m_rawPress,blocked)) {
        const QString id=hit->id;
        m_backend->clearPartSelection();
        m_backend->selectCanvasTarget(id,m_extendSelection);
        emit geometryPressed();
    } else if (!blocked && !m_extendSelection) {
        m_backend->clearPartSelection();
        m_backend->selectCanvasItems({});
    }
}

void BoardItem::selectArea(QPointF end)
{
    const auto &doc=m_backend->document();
    const QRectF area=QRectF(m_press,end).normalized();
    QVector<QString> ids;
    for (const auto &item:doc.items) {
        if (CutGesture::matches(m_tool) && !doc.canCut(item)) continue;
        if ((m_extendSelection && item.selected) || area.intersects(item.selectionBounds()))
            ids.append(item.id);
    }
    m_backend->clearPartSelection();
    m_backend->selectCanvasItems(ids);
}

void BoardItem::mouseReleaseEvent(QMouseEvent *event)
{
    trackCursor(event);
    const auto refresh=qScopeGuard([this]{refreshCursor();});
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
            const Document &document = m_backend->document();
            if (m_fineTune && m_tool=="select") {
                const auto part=partAt(toScene(point),event->modifiers(),false);
                if (!part.id.isEmpty() && !part.tangent) {
                    m_backend->selectPart(part.id,part.edge,part.node);
                    emit geometryPressed();
                    emit objectMenuRequested(point,false);
                    event->accept();
                    return;
                }
            }
            if (const Item *target = document.hitTest(toScene(point), 4 * unitsPerPixel())) {
                if (!target->selected) {
                    const QString id = target->id;
                    m_backend->selectCanvasTarget(id);
                    m_backend->clearPartSelection();
                }
                emit geometryPressed();
                emit objectMenuRequested(point,false);
            } else emit objectMenuRequested(point,true);
        }
        event->accept();
        return;
    }
    if (!m_backend) {
        QQuickPaintedItem::mouseReleaseEvent(event);
        return;
    }
    if (m_localDrag) {
        updatePointDrag(toScene(event->position()),event->modifiers().testFlag(Qt::ShiftModifier));
        finishPointDrag(true);
        event->accept();
        return;
    }
    event->accept();
    if(m_input.field>=0) {m_input.released=true;emit measurementsChanged();return;}
    finishGesture(snap(toScene(event->position()),event->modifiers()),event->modifiers(),contains(event->position()));
}

void BoardItem::finishGesture(QPointF end,Qt::KeyboardModifiers mods,bool inside)
{
    const auto placement=m_dragging && m_tool=="place" && inside && !m_pendingSymbol.isEmpty();
    m_cursor=end;
    const auto placed=placement ? std::optional{componentAt(end)} : std::nullopt;
    if (m_dragSnapshotTaken && m_tool=="select" && !m_marquee) {
        applySelectionDrag(mods);
    }
    const bool selecting=m_marquee;
    if (m_dragging && selecting && m_moved) selectArea(end);
    else if (m_dragging && CutGesture::matches(m_tool) && !m_moved) selectToolTarget();
    m_marquee = false;
    const auto originals=std::move(m_original);
    m_guideLabels.clear();
    update();
    const bool wasDragging = m_dragging;
    m_dragging = false;
    emit draggingChanged();
    if (m_dragSnapshotTaken && m_backend) {
        m_backend->commitDrag(originals);
        m_dragSnapshotTaken = false;
    }

    if (wasDragging && pathTool()) {
        const bool swept = QLineF(m_press, end).length() > 2 * unitsPerPixel();
        m_cursor = end;
        const PathSession current{m_tool,QPolygonF(m_pending),m_handles};
        auto next=current.advanced(m_press,end,swept,unitsPerPixel());
        if (!next) {
            m_backend->setHint(QStringLiteral("圆弧需要三个不同且不共线的点"));
        } else {
            m_handles=next->handles;
            m_pending=next->anchors;
            m_backend->recordPath(std::move(*next));
            emit pendingPathChanged(m_pending.size());
        }
        m_moved = false;
        update();
        return;
    }

    if (m_tool == QLatin1String("select")) {
        m_moved = false;
        return;
    }

    if (wasDragging && CutGesture::matches(m_tool) && (selecting || !m_moved)) {
        m_moved=false;
        emit interactionFinished();
        return;
    }
    if (wasDragging && CutGesture::matches(m_tool) && m_moved) {
        const CutGesture cut{m_press,end,unitsPerPixel(),m_tool=="cutBordered"};
        if (!cut.valid()) m_backend->setHint(QStringLiteral("请拖出更长的切割线"));
        else m_backend->command(cut.command());
        m_moved = false;
        m_press = end;
        update();
        emit interactionFinished();
        return;
    }

    if (!wasDragging) {
        return;
    }

    if (placed) {
        m_backend->addDrawnItem(*placed);
        m_lastPlacement = end;
        m_cursor = end;
    } else if (const auto item = dragItem(end)) {
        m_backend->addDrawnItem(*item);
    }
    m_moved = false;
    m_press = end;
    update();
    emit interactionFinished();
}

void BoardItem::hoverMoveEvent(QHoverEvent *event)
{
    trackCursor(event);
    const auto refresh=qScopeGuard([this]{refreshCursor();});
    if(m_input.released && m_input.field<0) {
        m_cursor=snap(toScene(event->position()),event->modifiers());
        if (m_tool=="select") applySelectionDrag(event->modifiers());
        emit measurementsChanged();
        update();
    }
    if (m_dragging) return; // A synthetic hover must not overwrite the grabbed pointer.
    m_pointerOnBoard = true;
    if (m_tool=="place" || !m_pending.isEmpty()) {
        m_cursor = snap(toScene(event->position()));
        if (m_tool=="place" && m_lastPlacement==m_cursor) {
            m_guideLabels.clear();
            m_snapHit.reset();
        }
    }
    if (m_tool=="place" || !m_pending.isEmpty()) update();
    QQuickPaintedItem::hoverMoveEvent(event);
}

void BoardItem::hoverLeaveEvent(QHoverEvent *event)
{
    m_pointerOnBoard = false;
    m_snapHit.reset();
    if (m_tool == "place" || !m_pending.isEmpty())
        update();
    QQuickPaintedItem::hoverLeaveEvent(event);
}

} // namespace trace
