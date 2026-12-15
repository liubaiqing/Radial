#include "tools/pathsession.h"
#include <QLineF>

namespace trace {
void DrawingTools::applyDefaultStyle(Item &item)
{
    if (item.kind == Kind::Text || item.kind == Kind::Formula)
        item.stroke = QColor(QStringLiteral("#233454"));
    if (item.kind!=Kind::Symbol && item.kind!=Kind::Text && item.kind!=Kind::Formula)
        item.stroke=Qt::black;
    if (item.kind == Kind::Rect || item.kind == Kind::Ellipse)
        item.fill = QColor(QStringLiteral("#E8DEF9"));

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

std::optional<Item> DrawingTools::curveItem(const QString &tool,const QPolygonF &points,const QPolygonF &handles)
{
    if (points.isEmpty())
        return std::nullopt;
    Item item;
    item.kind = Kind::Curve;
    item.width = 0.8 * 4 / 3;
    item.pos = points.first();
    item.nodes.append(QPointF());
    if (tool == "curve" || tool == "arc") {
        for (int i=2; i<points.size(); i+=2) {
            const int from = item.nodes.size()-1;
            const QPointF through = points.at(i-1)-item.pos, end = points.at(i)-item.pos;
            if (tool == "arc" && Item::circularArc(item.nodes.last(),through,end).isEmpty())
                break;
            item.nodes.append(end);
            item.edges.append({from,from+1,true,through,{}, {},
                               tool == "arc" ? CurveForm::Arc : CurveForm::Quadratic});
        }
    } else {
        for (int i=1; i<points.size(); ++i) {
            const QPointF start = points.at(i-1)-item.pos, end = points.at(i)-item.pos;
            item.nodes.append(end);
            if (tool == "spline") {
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
    DrawingTools::applyDefaultStyle(item);
    return item;
}

std::optional<Item> PathSession::geometry() const
{
    const auto &points=anchors;
    if (tool != "pen") return DrawingTools::curveItem(tool,points,handles);
    if (points.size()<2) return std::nullopt;

    Item item;
    item.pos = points.first();
    item.points.reserve(points.size());
    for (const auto &point : points)
        item.points.append(point-item.pos);
    DrawingTools::applyDefaultStyle(item);
    return item;
}

Item DrawingTools::component(const QString &symbol,int sides,QPointF position)
{
    Item item=Item::mathShape(symbol,sides);
    if (!item.shape.isEmpty()) {
        item.pos=position-item.geometryCenter();
        return item;
    }
    item.kind = Kind::Symbol;
    item.symbol = symbol;
    item.pos = position;
    DrawingTools::applyDefaultStyle(item);
    return item;
}

bool DrawingTools::isPath(const QString &tool)
{
    return tool=="pen" || tool=="curve" || tool=="cubic" || tool=="arc" || tool=="spline";
}

bool DrawingTools::isDrawing(const QString &tool)
{
    return isPath(tool) || tool=="line" || tool=="arrow" || tool=="rect" || tool=="ellipse" ||
           tool=="place" || tool=="text" || tool=="formula" || CutGesture::matches(tool);
}

QVariantMap CutGesture::command() const
{
    if (!valid()) return {};
    return {{"op","cut"},{"bordered",bordered},{"gap",gap()},{"x1",start.x()},{"y1",start.y()},{"x2",end.x()},{"y2",end.y()}};
}

std::optional<PathSession> PathSession::advanced(QPointF press,QPointF end,bool dragging,double pixel) const
{
    auto next=*this;
    next.anchors=through(press,end,dragging,pixel);
    const auto &points=next.anchors;
    if (points.size()>anchors.size()) {
        if (tool=="arc" && points.size()>=3 && points.size()%2==1 &&
            Item::circularArc(points.at(points.size()-3),points.at(points.size()-2),points.last()).isEmpty())
            return std::nullopt;
        if (tool=="cubic") next.handles.append(dragging ? end-press : QPointF());
    }
    return next;
}

QPolygonF PathSession::through(QPointF press,QPointF end,bool dragging,double pixel) const
{
    QPolygonF points(anchors);
    if (tool == "cubic") {
        const auto anchor = dragging ? press : end;
        if (points.isEmpty() || anchor != points.last()) points.append(anchor);
        return points;
    }
    if (dragging && points.isEmpty() && (tool == "curve" || tool == "pen"))
        points.append(press);
    if (dragging && tool == "curve" && points.size()%2 == 1) {
        const QPointF start = points.last(), delta = end-start;
        const bool straightSweep = QLineF(start,press).length() <= 2 * pixel;
        points.append(straightSweep ? start+(delta+QPointF(delta.y(),-delta.x()))/2 : press);
    }
    if (points.isEmpty() || end != points.last())
        points.append(end);
    return points;
}

std::optional<Item> DrawingTools::drag(const QString &tool,QPointF press,QPointF end,double pixel)
{
    const double minimumSize = 2 * pixel;
    Item item;
    if (tool == "line" || tool == "arrow") {
        if (QLineF(press, end).length() <= minimumSize)
            return std::nullopt;
        item.kind = tool == "line" ? Kind::Path : Kind::Arrow;
        item.pos = press;
        item.points = {QPointF(), end - press};
        item.width = 0.8 * 4 / 3;
    } else if (tool == "rect" || tool == "ellipse") {
        const QRectF box = QRectF(press, end).normalized();
        if (box.width() <= minimumSize || box.height() <= minimumSize)
            return std::nullopt;
        item.kind = tool == "rect" ? Kind::Rect : Kind::Ellipse;
        item.pos = box.topLeft();
        item.w = box.width();
        item.h = box.height();
    } else {
        return std::nullopt;
    }
    DrawingTools::applyDefaultStyle(item);
    return item;
}

} // namespace trace
