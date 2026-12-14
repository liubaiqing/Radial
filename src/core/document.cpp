#include <QCache>
#include "core/document.h"

#include <QJsonDocument>
#include <QPainterPathStroker>
#include <QHash>
#include <QSvgRenderer>

#include "geometry/session_symbols.h"
#include "services/formula.h"
#include <QTransform>
#include <algorithm>

namespace trace {

namespace {
constexpr int kHistoryLimit = 60;
}

Document::Document()
{
    resetHistory();
}

// ---------------------------------------------------------------- 查询

Item *Document::find(const QString &id)
{
    for (Item &item : items)
        if (item.id == id)
            return &item;
    return nullptr;
}

const Item *Document::find(const QString &id) const
{
    for (const Item &item : items)
        if (item.id == id)
            return &item;
    return nullptr;
}

int Document::indexOf(const QString &id) const
{
    for (int i = 0; i < items.size(); ++i)
        if (items.at(i).id == id)
            return i;
    return -1;
}

QVector<Item *> Document::selectedItems()
{
    QVector<Item *> result;
    for (Item &item : items)
        if (item.selected)
            result.append(&item);
    return result;
}

QRectF Document::selectionBounds() const
{
    QRectF box;
    for (const Item &item : items) {
        if (!item.selected)
            continue;
        const QRectF bounds = item.selectionBounds();
        box = box.isNull() ? bounds : box.united(bounds);
    }
    return box;
}

Item *Document::hitTest(const QPointF &point, double tolerance)
{
    const QVector<QString> hits = hitTestAll(point, tolerance);
    return hits.isEmpty() ? nullptr : find(hits.first());
}

QVector<QString> Document::hitTestAll(const QPointF &point, double tolerance)
{
    QVector<QString> hits;
    for (int i = items.size() - 1; i >= 0; --i) {
        const Item &item = items.at(i);
        if (!isEditable(item)) continue;
        if (item.kind == Kind::Text || item.kind == Kind::Formula) {
            if (item.sceneBounds().adjusted(-2, -2, 2, 2).contains(point))
                hits.append(item.id);
            continue;
        }
        if (!item.clip.isEmpty() && !QPolygonF(item.clip).containsPoint(
                item.localToScene().inverted().map(point),Qt::OddEvenFill)) continue;
        QPainterPathStroker stroker;
        // The board passes four screen pixels in scene units.
        if (item.isLinework()) {
            stroker.setCapStyle(Qt::RoundCap);
            stroker.setJoinStyle(Qt::RoundJoin);
            stroker.setWidth(2 * item.lineHitRadius(tolerance / 4.0));
        } else {
            stroker.setWidth(qMax(8.0, item.width + tolerance * 2));
        }
        const auto path=item.scenePath();
        if (stroker.createStroke(path).contains(point) || path.contains(point))
            hits.append(item.id);
    }
    return hits;
}

QString Document::nextId()
{
    QString candidate;
    do {
        candidate = QStringLiteral("o%1").arg(m_serial++);
    } while (find(candidate) != nullptr || m_groups.contains(candidate));
    return candidate;
}

void Document::refreshZ()
{
    for (int i = 0; i < items.size(); ++i)
        items[i].z = i;
}

void Document::moveToTop(const QVector<QString> &ids)
{
    restackLayers(ids,QStringLiteral("front"));
}

void Document::moveToBottom(const QVector<QString> &ids)
{
    restackLayers(ids,QStringLiteral("back"));
}

void Document::raise(const QVector<QString> &ids)
{
    restackLayers(ids,QStringLiteral("up"));
}

void Document::lower(const QVector<QString> &ids)
{
    restackLayers(ids,QStringLiteral("down"));
}

// ---------------------------------------------------------------- 编辑

Item &Document::add(Item item)
{
    if (item.id.isEmpty())
        item.id = nextId();
    item.selected = false;
    if (!item.group.isEmpty() && (item.group==item.id || find(item.group))) item.group.clear();
    if (!item.group.isEmpty() && !m_groups.contains(item.group)) {
        m_groups.insert(item.group,{newGroupName(),{}});
        m_layerOrder[QString{}].prepend(item.group);
    }
    const auto id=item.id;
    const auto group=item.group;
    m_layerOrder[group].prepend(id);
    items.append(item);
    if (group.isEmpty()) {
        items.last().z=items.size()-1;
        return items.last();
    }
    syncLayerOrder();
    return *find(id);
}

void Document::remove(const QString &id)
{
    const int index = indexOf(id);
    if (index < 0)
        return;
    m_layerOrder[items.at(index).group].removeAll(id);
    items.removeAt(index);
    selection.remove(id);
    m_layerSelection.remove(id);
    refreshZ();
}

void Document::setSelection(const QVector<QString> &ids)
{
    m_cutSelection=false;
    const QSet<QString> requested(ids.cbegin(),ids.cend());
    selection.clear();
    m_layerSelection.clear();
    for (Item &item : items) {
        item.selected = requested.contains(item.id) && isEditable(item);
        if (item.selected)
            selection.insert(item.id);
    }
}

void Document::toggleSelection(const QString &id)
{
    m_cutSelection=false;
    m_layerSelection.clear();
    for (Item &item : items) {
        if (item.id != id || !isEditable(item))
            continue;
        item.selected = !item.selected;
        if (item.selected)
            selection.insert(id);
        else
            selection.remove(id);
    }
}

void Document::clearSelection()
{
    m_cutSelection=false;
    for (Item &item : items)
        item.selected = false;
    selection.clear();
    m_layerSelection.clear();
}

// ---------------------------------------------------------------- 绘制

QRectF Document::contentBounds() const
{
    QRectF bounds;
    for (const auto &item : items) {
        if (!isVisible(item)) continue;
        const auto itemBounds = item.selectionBounds();
        if (!itemBounds.isEmpty())
            bounds = bounds.isEmpty() ? itemBounds : bounds.united(itemBounds);
    }
    return bounds;
}

namespace {
double lineSide(const QPointF &point, const QPointF &a, const QPointF &b)
{
    return (b.x() - a.x()) * (point.y() - a.y()) - (b.y() - a.y()) * (point.x() - a.x());
}

QVector<QPointF> clipHalfPlane(const QVector<QPointF> &polygon, const QPointF &a, const QPointF &b,
                               bool keepPositive)
{
    QVector<QPointF> result;
    if (polygon.isEmpty())
        return result;
    const int count = polygon.size();
    for (int i = 0; i < count; ++i) {
        const QPointF current = polygon.at(i);
        const QPointF next = polygon.at((i + 1) % count);
        double dc = lineSide(current, a, b);
        double dn = lineSide(next, a, b);
        if (!keepPositive) {
            dc = -dc;
            dn = -dn;
        }
        if (dc >= 0)
            result.append(current);
        if ((dc >= 0) != (dn >= 0)) {
            const double t = dc / (dc - dn);
            result.append(current + (next - current) * t);
        }
    }
    return result;
}

// Test geometry, not the padded selection box. For a previously cut open path,
// intersect a hairline with its old mask so Qt cannot implicitly close the curve.
bool crossesCut(const Item &item,QPointF a,QPointF normal,const QPolygonF &region)
{
    auto path=item.scenePath();
    if (path.isEmpty()) return false;
    if (!region.isEmpty()) {
        QPainterPath mask;
        mask.addPolygon(region);
        mask.closeSubpath();
        if (item.isLinework() || item.kind==Kind::Symbol) {
            QPainterPathStroker stroker;
            stroker.setWidth(0.0001);
            stroker.setCapStyle(Qt::FlatCap);
            path=stroker.createStroke(path);
        }
        path=path.intersected(mask);
        if (path.isEmpty()) return false;
    }
    const QTransform basis(normal.x(),-normal.y(),normal.y(),normal.x(),0,0);
    const auto range=basis.map(path).boundingRect();
    const double offset=QPointF::dotProduct(a,normal);
    return range.left()<offset-0.0001 && range.right()>offset+0.0001;
}
}

Document::CutPieces Document::cutPreview(QPointF a,QPointF b,double gap) const
{
    CutPieces pieces;
    const double length=QLineF(a,b).length();
    if (length<1e-6 || !qIsFinite(length)) return pieces;
    const QPointF normal=QPointF(a.y()-b.y(),b.x()-a.x())/length;
    for (const auto &item:items) {
        if (!item.selected || !isEditable(item) || item.kind==Kind::Text || item.kind==Kind::Formula) continue;
        const auto map=item.localToScene();
        if (!map.isInvertible()) continue;
        auto region=map.map(QPolygonF(item.clip));
        if (!crossesCut(item,a,normal,region)) continue;
        if (region.isEmpty()) {
            const auto frame=item.sceneBounds().adjusted(-1,-1,1,1);
            region={frame.topLeft(),frame.topRight(),frame.bottomRight(),frame.bottomLeft()};
        }
        const auto inverse=map.inverted();
        auto half=[&](bool positive) {
            Item result=item;
            const auto polygon=clipHalfPlane(region,a,b,positive);
            result.clip=inverse.map(QPolygonF(polygon));
            result.pos+=normal*(positive?gap/2:-gap/2);
            return result;
        };
        auto first=half(true),second=half(false);
        if (first.clip.size()>=3 && second.clip.size()>=3)
            pieces.insert(item.id,{first,second});
    }
    return pieces;
}

QStringList Document::applyCut(const CutPieces &pieces)
{
    QStringList ids;
    const auto count=items.size();
    for (qsizetype i=0;i<count;++i) {
        const auto it=pieces.constFind(items.at(i).id);
        if (it==pieces.cend()) continue;
        items[i]=it->first;
        auto second=it->second;
        second.id=nextId();
        auto &order=m_layerOrder[second.group];
        order.insert(order.indexOf(it.key()),second.id);
        ids << it.key() << second.id;
        items.append(second);
    }
    syncLayerOrder();
    setSelection(ids);
    m_cutSelection=true;
    return ids;
}

void Document::paint(QPainter *painter, const QRectF &visible, const QVector<QRectF> &bounds,
                     const CutPieces &preview) const
{
    painter->setRenderHint(QPainter::Antialiasing,true);
    const bool cull=bounds.size()==items.size();
    for (qsizetype i=0;i<items.size();++i) {
        if (!preview.isEmpty()) {
            const auto it=preview.constFind(items.at(i).id);
            if (it!=preview.cend()) {
                paintItem(painter,it->first);
                paintItem(painter,it->second);
                continue;
            }
        }
        if (cull && !visible.intersects(bounds.at(i))) continue;
        if (!isVisible(items.at(i))) continue;
        paintItem(painter,items.at(i));
    }
}

namespace {

QSvgRenderer *sessionRenderer(const Item &item)
{
    const QString name = item.symbol;
    static QCache<QString,QSvgRenderer> cache(128);
    const QString key = name + item.stroke.name(QColor::HexArgb) + item.fill.name(QColor::HexArgb) + QString::number(item.width);
    if (auto *cached = cache.object(key)) return cached;

    const QJsonObject entry = sessionSymbols().value(name).toObject();
    const double w = entry.value(QStringLiteral("w")).toDouble(60);
    const double h = entry.value(QStringLiteral("h")).toDouble(55);
    QString svg = QStringLiteral(
                      "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %1 %2\" "
                      "fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\">")
                      .arg(w)
                      .arg(h);
    for (const QJsonValue &value : entry.value(QStringLiteral("parts")).toArray()) {
        const QJsonObject part = value.toObject();
        svg += QStringLiteral("<path d=\"%1\"").arg(part.value(QStringLiteral("d")).toString());
        QString fill = part.value(QStringLiteral("fill")).toString();
        if (item.isFilled() && !fill.isEmpty() && fill != "none") {
            fill = item.fill.name();
            svg += QStringLiteral(" fill-opacity='%1'").arg(item.fill.alphaF());
        }
        svg += fill.isEmpty() ? QStringLiteral(" fill=\"none\"")
                              : QStringLiteral(" fill=\"%1\"").arg(fill);
        QString stroke = part.value(QStringLiteral("stroke")).toString();
        if (!stroke.isEmpty() && stroke != "none" && (item.stroke != Item().stroke || item.width == 0)) {
            stroke = item.width == 0 ? QStringLiteral("none") : item.stroke.name();
            svg += QStringLiteral(" stroke-opacity='%1'").arg(item.stroke.alphaF());
        }
        if (!stroke.isEmpty())
            svg += QStringLiteral(" stroke=\"%1\"").arg(stroke);
        const double width = part.value(QStringLiteral("w")).toDouble(0)*item.width/1.7;
        if (width > 0)
            svg += QStringLiteral(" stroke-width=\"%1\"").arg(width);
        const QString dash = part.value(QStringLiteral("dash")).toString();
        if (!dash.isEmpty())
            svg += QStringLiteral(" stroke-dasharray=\"%1\"").arg(dash);
        svg += QStringLiteral("/>");
    }
    svg += QStringLiteral("</svg>");

    auto *renderer = new QSvgRenderer(svg.toUtf8());
    cache.insert(key, renderer);
    return renderer;
}

} // namespace

namespace {
// Segment geometry is either a line or one cubic. Keep its exact curve while
// shortening the visible shaft, leaving source endpoints and marker anchors intact.
QPainterPath shortenShaft(const QPainterPath &path, double start, double end)
{
    if (start<=0 && end<=0) return path;
    const double length=path.length();
    if (length<=start+end) return {};
    const double a=start>0?path.percentAtLength(start):0;
    const double b=end>0?path.percentAtLength(length-end):1;
    QPainterPath shaft(path.pointAtPercent(a));
    const auto last=path.pointAtPercent(b);
    if (path.elementCount()==4 && path.elementAt(1).isCurveTo()) {
        auto p=[&](int i) {const auto e=path.elementAt(i);return QPointF(e.x,e.y);};
        auto tangent=[&](double t) {
            return (1-t)*(1-t)*(p(1)-p(0))+2*t*(1-t)*(p(2)-p(1))+t*t*(p(3)-p(2));
        };
        shaft.cubicTo(shaft.currentPosition()+(b-a)*tangent(a),last-(b-a)*tangent(b),last);
    } else shaft.lineTo(last);
    return shaft;
}

double markerSetback(const QJsonObject &style, const QString &end, double capExtension)
{
    const auto marker=style.value(end).toString();
    if (marker.isEmpty() || marker=="none") return 0;
    const double length=style.value(end+"Length").toDouble(10);
    if (marker=="bar" || marker=="hook" || marker=="triangleOpen") return capExtension;
    if (marker.endsWith("Open")) return length+capExtension;
    const double join=marker=="stealth"?0.79:marker=="latex"?0.82:0.9;
    return length*join+capExtension;
}
}

void Document::paintItem(QPainter *painter, const Item &item) const
{
    painter->save();
    painter->translate(item.pos);
    const auto map=QTransform::fromScale(item.flipX ? -1 : 1,1)*item.linear;

    if (!item.clip.isEmpty()) {
        QPainterPath clipPath;
        clipPath.addPolygon(map.map(QPolygonF(item.clip)));
        clipPath.closeSubpath();
        painter->setClipPath(clipPath, Qt::IntersectClip);
    }
    if (item.isSessionSymbol() && item.edges.isEmpty()) {
        painter->setWorldTransform(map,true);
        const QSizeF box = item.sessionSymbolSize();
        sessionRenderer(item)->render(painter, QRectF(QPointF(0, 0), box));
        painter->restore();
        return;
    }

    if (item.kind == Kind::Text) {
        painter->setWorldTransform(map,true);
        painter->setPen(QPen(item.stroke));
        painter->setFont(item.resolvedFont());
        const QFontMetricsF metrics(item.resolvedFont());
        painter->drawText(QPointF(0, metrics.ascent()), item.text);
        painter->restore();
        return;
    }

    if (item.kind == Kind::Formula) {
        painter->setWorldTransform(map,true);
        QSvgRenderer *renderer = FormulaService::instance().renderer(item.text, item.stroke, item.fontSize);
        if (renderer && renderer->isValid()) {
            const QSizeF box = renderer->viewBoxF().size().scaled(QSizeF(4000, item.fontSize * 1.55),
                                                                  Qt::KeepAspectRatio);
            renderer->render(painter, QRectF(QPointF(0, -box.height()), box));
        } else {
            // 尚未渲染完成：占位虚线框，便于定位
            QFont font(QStringLiteral("IBM Plex Mono"));
            font.setPixelSize(qMax(1.0, item.fontSize * 0.8));
            painter->setFont(font);
            painter->setPen(QPen(item.stroke));
            const QFontMetricsF metrics(font);
            painter->drawText(QPointF(0, metrics.ascent()), item.text);
        }
        painter->restore();
        return;
    }



    if (!item.edges.isEmpty()) {
        if (item.kind == Kind::Symbol) {
            int part=-1,previous=-1;
            QColor partFill;
            QPainterPath fillPath;
            for (const auto &edge : item.edges) {
                const int next=edge.style.value("part").toInt();
                if (next!=part) {
                    if (partFill.isValid())painter->fillPath(map.map(fillPath),partFill);
                    part=next;
                    partFill=QColor(edge.style.value("partFill").toString());
                    fillPath={};previous=-1;
                }
                if (previous!=edge.from) fillPath.moveTo(item.nodes.at(edge.from));
                const auto segment = item.edgePath(edge);
                if (!segment.isEmpty()) fillPath.connectPath(segment);
                previous=edge.to;
            }
            if (partFill.isValid())painter->fillPath(map.map(fillPath),partFill);
        } else if (item.isFilled()) painter->fillPath(map.map(item.localPath()),item.fill);
        for (const auto &edge : item.edges) {
            auto style=item.lineStyle;
            for (auto it=edge.style.begin();it!=edge.style.end();++it) style[it.key()]=it.value();
            QColor color(style.value("stroke").toString(item.stroke.name(QColor::HexArgb)));
            color.setAlphaF(color.alphaF()*qBound(0.0,style.value("opacity").toDouble(1),1.0));
            const double width=style.value("width").toDouble(item.width);
            const QString pattern=style.value("pattern").toString();
            const QString cap=style.value("cap").toString();
            QPen pen(color,width,Qt::SolidLine,cap=="round"?Qt::RoundCap:cap=="square"?Qt::SquareCap:Qt::FlatCap);
            const QMap<QString,QList<qreal>> rhythms{
                {"dash",{6,4}},{"dense",{3,2}},{"loose",{6,9}},{"dot",{0.15,3}},
                {"dashdot",{7,3,1,3}},{"dashdotdot",{7,3,1,3,1,3}}};
            if (width>0 && rhythms.contains(pattern)) {
                auto rhythm=rhythms.value(pattern);
                for (auto &v : rhythm) v *= (96./72.)/width;
                pen.setDashPattern(rhythm);
            }
            if (width>0 && pattern.isEmpty() && style.contains("absoluteDash")) {
                QList<qreal> rhythm;
                for (auto value : style.value("absoluteDash").toArray()) rhythm.append(value.toDouble()/width);
                if (!rhythm.isEmpty()) pen.setDashPattern(rhythm);
            }
            const auto path=map.map(item.edgePath(edge));
            const double capExtension=pen.capStyle()==Qt::FlatCap?0:width*(pattern=="double"?1.35:0.5);
            const auto shaft=shortenShaft(path,markerSetback(style,"start",capExtension),markerSetback(style,"end",capExtension));
            painter->setBrush(Qt::NoBrush);
            if (width>0 && pattern!="none") {
                if (pattern=="double") {
                    QPainterPathStroker outer,inner;
                    outer.setWidth(width*2.7);inner.setWidth(width*0.75);
                    outer.setCapStyle(pen.capStyle());inner.setCapStyle(pen.capStyle());
                    painter->fillPath(outer.createStroke(shaft).subtracted(inner.createStroke(shaft)),color);
                } else {
                    painter->setPen(pen); painter->drawPath(shaft);
                }
            }
            for (bool start : {false,true}) {
                const auto marker=Item::markerPath(path,start,style);
                if (marker.isEmpty()) continue;
                const auto key=style.value(start?"start":"end").toString();
                if (key.endsWith("Open") || key=="bar" || key=="hook") {
                    painter->setPen(QPen(color,qMax(0.75,width),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                    painter->drawPath(marker);
                } else painter->fillPath(marker,color);
            }
        }
        painter->restore();
        return;
    }
    QPen pen(item.stroke, item.width, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin);
    painter->setPen(item.width > 0 ? pen : QPen(Qt::NoPen));
    painter->setBrush(item.isFilled() ? QBrush(item.fill) : Qt::NoBrush);
    const QPainterPath path = map.map(item.localPath());
    if (item.kind==Kind::Arrow) {
        const double length=path.length();
        painter->drawPath(shortenShaft(path,0,qMin(13.0,length*0.32)*0.85));
    } else painter->drawPath(path);

    const QPainterPath ink = map.map(item.localInk());
    if (!ink.isEmpty()) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QBrush(item.stroke));
        painter->drawPath(ink);
    }
    painter->restore();
}

// ---------------------------------------------------------------- 序列化

QJsonObject Document::toJson(bool withSelection) const
{
    QJsonArray array;
    for (const Item &item : items)
        array.append(item.toJson(withSelection));
    QJsonObject object;
    object["items"] = array;
    writeLayers(object);
    return object;
}

void Document::fromJson(const QJsonObject &object)
{
    items.clear();
    m_cutSelection=false;
    m_groups.clear();
    selection.clear();
    QSet<QString> ids;
    for (const QJsonValue &value : object.value(QStringLiteral("items")).toArray()) {
        Item item = Item::fromJson(value.toObject());
        if (item.id.isEmpty() || ids.contains(item.id))
            item.id = nextId();
        ids.insert(item.id);
        if (item.selected)
            selection.insert(item.id);
        items.append(item);
    }
    readLayers(object);
    refreshZ();
}

QJsonArray Document::selectionJson() const
{
    QJsonArray array;
    for (const Item &item : items)
        if (item.selected)
            array.append(item.id);
    return array;
}

// ---------------------------------------------------------------- 历史

void Document::resetHistory()
{
    m_history.clear();
    m_cursor = -1;
    pushState();
}

QJsonObject Document::state() const
{
    auto snapshot = toJson(false);
    snapshot["selection"] = selectionJson();
    if (separateCutFrames()) snapshot["cutSelection"]=true;
    if (!m_layerSelection.isEmpty()) {
        auto ids=m_layerSelection.values();
        ids.sort();
        snapshot["layerSelection"]=QJsonArray::fromStringList(ids);
    }
    return snapshot;
}

void Document::load(const QJsonObject &state)
{
    fromJson(state);
    QVector<QString> ids;
    for (const QJsonValue &value : state.value(QStringLiteral("selection")).toArray())
        ids.append(value.toString());
    if (state.contains("layerSelection")) {
        QStringList layers;
        for (const auto &value:state.value("layerSelection").toArray()) layers.append(value.toString());
        selectLayers(layers);
    } else setSelection(ids);
    m_cutSelection=state.value("cutSelection").toBool();
}

void Document::pushState()
{
    if (m_staging) return;
    const QJsonObject current = state();
    if (m_cursor >= 0 && m_cursor < m_history.size()) {
        // 只有选择变化时不产生新步骤，只刷新当前状态里的选择集
        auto previous = m_history.at(m_cursor);
        previous["selection"] = current.value("selection");
        previous["cutSelection"]=current.value("cutSelection");
        if (current.contains("layerSelection")) previous["layerSelection"]=current.value("layerSelection");
        else previous.remove("layerSelection");
        if (previous == current) {
            m_history[m_cursor] = current;
            return;
        }
    }
    while (m_history.size() > m_cursor + 1)
        m_history.removeLast();
    m_history.append(current);
    if (m_history.size() > kHistoryLimit)
        m_history.removeFirst();
    m_cursor = m_history.size() - 1;
}

bool Document::undo()
{
    if (m_cursor <= 0)
        return false;
    --m_cursor;
    load(m_history.at(m_cursor));
    return true;
}

bool Document::redo()
{
    if (m_cursor + 1 >= m_history.size())
        return false;
    ++m_cursor;
    load(m_history.at(m_cursor));
    return true;
}

} // namespace trace
