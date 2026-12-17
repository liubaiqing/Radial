#include "tools/pathsession.h"
#include "qmlapi/boarditem.h"
#include "qmlapi/backend.h"
#include <QQuickWindow>
#include <QMouseEvent>
#include <QtMath>

namespace trace {
void BoardItem::trackCursor(const QSinglePointEvent *event)
{
    m_pointer=event->position();
    m_mods=event->modifiers();
}

const Item *BoardItem::pointerTarget(QPointF point,bool &blocked) const
{
    const auto &doc=m_backend->document();
    const double unit=unitsPerPixel();
    for (qsizetype i=doc.items.size();i-->0;) {
        const auto &item=doc.items.at(i);
        const double pad=qMax(4.+4*unit,item.lineHitRadius(unit));
        if (m_renderBounds.size()==doc.items.size() &&
            !m_renderBounds.at(i).adjusted(-pad,-pad,pad,pad).contains(point)) continue;
        if (!doc.isVisible(item) || !Document::hitsItem(item,point,4*unit)) continue;
        if (CutGesture::matches(m_tool) ? doc.canCut(item) : doc.isEditable(item)) return &item;
        blocked=true;
    }
    return nullptr;
}

void BoardItem::refreshCursor()
{
    if (!m_backend || (m_tool!="select" && m_tool!="text" && m_tool!="formula" && !CutGesture::matches(m_tool))) {
        if (m_lastCursor) { unsetCursor(); m_lastCursor.reset(); emit pointerActionChanged(); }
        return;
    }
    ToolCursor c;
    c.accent=m_cursorOptions.value("accent").value<QColor>();
    if (!c.accent.isValid()) c.accent=QColor("#6945DD");
    c.size=m_cursorOptions.value("size",28).toInt();
    if (c.size!=22 && c.size!=36) c.size=28;
    c.contrast=m_cursorOptions.value("contrast").toBool();
    c.dpr=window()?window()->effectiveDevicePixelRatio():1;
    c.active=dragging();
    const bool follow=m_cursorOptions.value("follow",true).toBool();
    const auto point=toScene(m_pointer);
    bool locked=false;
    auto rotate=[&](QPointF vector,double offset=0.) {
        if (!follow) return;
        if (QPointF::dotProduct(vector,vector)>1e-10)
            c.angle=qRound(qRadiansToDegrees(std::atan2(vector.y(),vector.x()))+offset);
        else if (m_lastCursor && m_lastCursor->shape==c.shape) c.angle=m_lastCursor->angle;
    };
    if (CutGesture::matches(m_tool)) {
        const bool extend=m_dragging ? m_extendSelection : m_mods.testFlag(Qt::ShiftModifier);
        const bool picking=m_dragging ? m_marquee : extend || !m_backend->hasCutTarget();
        c.shape=picking ? ToolCursor::Pointer : ToolCursor::Scissors;
        if (!picking && m_dragging && m_moved)
            rotate(m_cursor-m_press,180.-qRadiansToDegrees(std::atan2(16.,13.)));
        if (!m_dragging) {
            const auto *hit=pointerTarget(point,locked);
            c.hot=hit!=nullptr;
            if (extend) c.badge=hit && hit->selected ? ToolCursor::Remove : ToolCursor::Add;
            if (picking && locked && !hit) c.badge=ToolCursor::Forbidden;
        } else if (extend) c.badge=ToolCursor::Add;
    } else if (m_tool!="select") {
        c.shape=ToolCursor::Text;
        c.hot=pointerTarget(point,locked);
    } else {
        c.fine=m_fineTune;
        HandleHit h;
        PartHit part;
        if (!dragging()) {
            part=partAt(point,m_mods,true);
            if (part.id.isEmpty()) h=transformAt(point);
            if (!h && m_fineTune) part=partAt(point,m_mods,false);
        } else if (!m_localDrag && !m_marquee) {
            h.x=m_rx; h.y=m_ry; h.rod=m_geometryHandle; h.center=m_transformCenter;
        }
        if (m_localDrag || !part.id.isEmpty()) {
            c.hot=true;
            if (m_localDrag && m_endpointPivot) {
                c.shape=ToolCursor::Stretch;
                rotate(m_pointDragLast-*m_endpointPivot);
            } else if (!part.direction.isNull()) {
                c.shape=ToolCursor::Stretch;
                rotate(part.direction);
            } else if (m_localDrag ? m_curveHandle!=0 : part.tangent!=0) c.shape=ToolCursor::Tangent;
            else c.shape=m_localDrag || part.node>=0 ? ToolCursor::Node : ToolCursor::Edge;
        } else if (h) {
            c.hot=true;
            if (h.rod>=0) { c.shape=ToolCursor::Rod; rotate(point-h.center); }
            else {
                c.shape=ToolCursor::Stretch;
                c.angle=h.x && h.y ? (h.x==h.y ? 45 : -45) : h.x ? 0 : 90;
            }
        } else if (m_dragging) {
            if (!m_marquee) c.shape=ToolCursor::Move;
        } else if (const auto *item=pointerTarget(point,locked)) {
            c.hot=true;
            if (m_mods.testFlag(Qt::ShiftModifier))
                c.badge=item->selected ? ToolCursor::Remove : ToolCursor::Add;
            else c.shape=ToolCursor::Move;
        }
        if (c.active && m_mods.testFlag(Qt::ShiftModifier) &&
            ((m_localDrag && m_endpointPivot) || h.x || h.y)) c.badge=ToolCursor::Constraint;
    }
    if (c.active && m_snap && m_points && m_snapHit && c.badge==ToolCursor::None) c.badge=ToolCursor::Snap;
    if (c.badge!=ToolCursor::Forbidden && !m_cursorOptions.value("badges",true).toBool()) c.badge=ToolCursor::None;
    if (locked && !c.hot && !c.active && m_tool=="select") c.badge=ToolCursor::Forbidden;
    if (m_lastCursor && *m_lastCursor==c) return;
    setCursor(c.render());
    const auto previous=pointerAction();
    m_lastCursor=c;
    if (previous!=pointerAction()) emit pointerActionChanged();
}

QString BoardItem::pointerAction() const
{
    if (!m_lastCursor) return {};
    const auto &c=*m_lastCursor;
    if (c.badge==ToolCursor::Forbidden) return "locked";
    switch(c.shape) {
    case ToolCursor::Rod: return "rod";
    case ToolCursor::Stretch: return c.fine ? "endpoint" : "stretch";
    case ToolCursor::Node: return "node";
    case ToolCursor::Tangent: return "tangent";
    case ToolCursor::Edge: return "edge";
    case ToolCursor::Move: return "move";
    default: return {};
    }
}
}
