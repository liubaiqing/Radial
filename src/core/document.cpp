#include "core/document.h"

#include <QJsonDocument>
#include <QPainterPathStroker>
#include <QHash>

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

// Numeric dimensions exclude fixed stroke and hit-test padding.
QRectF Document::selectionGeometry() const
{
    QRectF box;
    bool first=true;
    for (const auto &item:items) if (item.selected) {
        auto rect=item.scenePath().boundingRect();
        if (rect.isNull() || item.kind==Kind::Text || item.kind==Kind::Formula)
            rect=item.localToScene().mapRect(item.localBounds());
        if (!item.clip.isEmpty())
            rect=rect.intersected(item.localToScene().map(QPolygonF(item.clip)).boundingRect());
        box=first ? rect : box.united(rect);
        first=false;
    }
    return box;
}

bool Document::applySelectionFrame(const QVariantMap &frame)
{
    if (selection.isEmpty() || frame.isEmpty()) return false;
    const auto bounds=selectionGeometry();
    double x=bounds.left(),y=bounds.top(),sx=1,sy=1;
    bool lock=false;
    for (auto it=frame.cbegin();it!=frame.cend();++it) {
        if (it.key()=="lockRatio") {
            if (it.value().typeId()!=QMetaType::Bool) return false;
            lock=it.value().toBool();
            continue;
        }
        bool ok=false;
        const auto v=it.value().toDouble(&ok);
        if (!ok || !qIsFinite(v) || it.value().typeId()==QMetaType::Bool) return false;
        if (it.key()=="x") x=v;
        else if (it.key()=="y") y=v;
        else if (it.key()=="w" && bounds.width()>0 && v>0) sx=v/bounds.width();
        else if (it.key()=="h" && bounds.height()>0 && v>0) sy=v/bounds.height();
        else return false;
    }
    if (lock) {
        if (frame.size()==1 || (frame.contains("w") && frame.contains("h") && !qFuzzyCompare(sx,sy))) return false;
        if (frame.contains("w")) sy=sx;
        else sx=sy;
    }
    if (selection.size()<2 || !qIsFinite(sx) || !qIsFinite(sy)) return false;
    const QTransform map(sx,0,0,sy,x-bounds.left()*sx,y-bounds.top()*sy);
    if (!map.isInvertible() || !qIsFinite(map.dx()) || !qIsFinite(map.dy())) return false;
    for (auto &item:items) if (item.selected) item.transformInScene(map);
    return true;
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

const Item *Document::hitTest(const QPointF &point, double tolerance) const
{
    const QVector<QString> hits = hitTestAll(point, tolerance);
    return hits.isEmpty() ? nullptr : find(hits.first());
}

bool Document::hitsItem(const Item &item,const QPointF &point,double tolerance)
{
    if (item.kind == Kind::Text || item.kind == Kind::Formula) {
        if (item.sceneBounds().adjusted(-2, -2, 2, 2).contains(point))
            return true;
        return false;
    }
    if (!item.clip.isEmpty() && !QPolygonF(item.clip).containsPoint(
            item.localToScene().inverted().map(point),Qt::OddEvenFill)) return false;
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
    // Conservative broad phase before building the full stroke outline.
    const auto pad=stroker.width()*2;
    if (!path.controlPointRect().adjusted(-pad,-pad,pad,pad).contains(point)) return false;
    if (stroker.createStroke(path).contains(point) || path.contains(point))
        return true;
    return false;
}

QVector<QString> Document::hitTestAll(const QPointF &point, double tolerance) const
{
    QVector<QString> hits;
    for (int i = items.size() - 1; i >= 0; --i) {
        const Item &item = items.at(i);
        if (!isEditable(item)) continue;
        if (hitsItem(item,point,tolerance)) hits.append(item.id);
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
    m_lastSelected=ids.isEmpty()?QString{}:ids.constLast();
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
        if (item.selected) m_lastSelected=id;
        if (item.selected)
            selection.insert(id);
        else
            selection.remove(id);
    }
}

void Document::clearSelection()
{
    m_lastSelected.clear();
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

// Restrict new strokes to the interior spans of closed contours. In particular,
// do not draw a chord across open curves, holes or the gaps of concave shapes.
QVector<QLineF> cutSpans(const Item &item,QPointF a,QPointF normal,const QTransform &inverse)
{
    if (item.isSessionSymbol()) return {};
    const auto path=item.scenePath();
    QPainterPath closed;
    closed.setFillRule(path.fillRule());
    QVector<double> crossings;
    const QPointF along(normal.y(),-normal.x());
    const auto contours=path.toSubpathPolygons(QTransform::fromScale(16,16));
    for (auto polygon:contours) {
        if (polygon.size()<3 || (!polygon.isClosed() && (item.isLinework() || !item.isFilled()))) continue;
        for (auto &p:polygon) p/=16;
        if (!polygon.isClosed()) polygon.append(polygon.first());
        closed.addPolygon(polygon);
        for (qsizetype i=1;i<polygon.size();++i) {
            const auto p=polygon.at(i-1)-a, q=polygon.at(i)-a;
            const double u=QPointF::dotProduct(p,normal), v=QPointF::dotProduct(q,normal);
            if ((u>0)==(v>0)) continue;
            crossings.append(QPointF::dotProduct(p+(q-p)*(u/(u-v)),along));
        }
    }
    std::sort(crossings.begin(),crossings.end());
    QVector<QLineF> spans;
    for (qsizetype i=1;i<crossings.size();++i) {
        const QLineF span(a+along*crossings[i-1],a+along*crossings[i]);
        if (span.length()>1e-8 && closed.contains(span.center())) spans.append(inverse.map(span));
    }
    return spans;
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

bool Document::canCut(const Item &item) const
{
    return isEditable(item) && item.kind!=Kind::Text && item.kind!=Kind::Formula &&
           item.localToScene().isInvertible();
}

bool Document::hasCutTarget() const
{
    if (selection.isEmpty()) return false;
    for (const auto &item:items)
        if (item.selected && canCut(item)) return true;
    return false;
}

Document::CutPieces Document::cutPreview(QPointF a,QPointF b,double gap,bool bordered) const
{
    CutPieces pieces;
    const double length=QLineF(a,b).length();
    if (length<1e-6 || !qIsFinite(length)) return pieces;
    const QPointF normal=QPointF(a.y()-b.y(),b.x()-a.x())/length;
    for (const auto &item:items) {
        if (!item.selected || !canCut(item)) continue;
        const auto map=item.localToScene();
        auto region=map.map(QPolygonF(item.clip));
        if (!crossesCut(item,a,normal,region)) continue;
        if (region.isEmpty()) {
            const auto frame=item.sceneBounds().adjusted(-1,-1,1,1);
            region={frame.topLeft(),frame.topRight(),frame.bottomRight(),frame.bottomLeft()};
        }
        const auto inverse=map.inverted();
        const auto borders=bordered ? cutSpans(item,a,normal,inverse) : QVector<QLineF>{};
        auto half=[&](bool positive) {
            Item result=item;
            const auto polygon=clipHalfPlane(region,a,b,positive);
            result.clip=inverse.map(QPolygonF(polygon));
            result.cutBorders+=borders;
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
    return withSelectionState(toJson(false));
}

QJsonObject Document::withSelectionState(QJsonObject snapshot) const
{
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
    appendSnapshot(state());
}

// Drawing publishes one new item. Reuse the committed prefix only for an
// append in the same order. Group insertion can reorder existing siblings.
void Document::pushAppendState(const QString &id)
{
    if (m_staging) return;
    if (m_cursor<0 || m_cursor>=m_history.size() || items.isEmpty() ||
        items.constLast().id!=id || !items.constLast().group.isEmpty()) return pushState();
    QJsonArray array=m_history.at(m_cursor).value("items").toArray();
    if (array.size()+1!=items.size()) return pushState();
    for (qsizetype i=0;i<array.size();++i)
        if (array.at(i).toObject().value("id").toString()!=items.at(i).id) return pushState();
    array.append(items.constLast().toJson(false));
    QJsonObject snapshot{{"items",array}};
    writeLayers(snapshot);
    appendSnapshot(withSelectionState(snapshot));
}

// A pointer transform changes geometry only. Reuse committed JSON for untouched
// items, checking identity and order before reusing the previous array.
void Document::pushDragState(const QVector<Item> &originals)
{
    if (m_staging) return;
    if (m_cursor<0 || m_cursor>=m_history.size()) return pushState();
    QJsonArray array=m_history.at(m_cursor).value("items").toArray();
    if (array.size()!=items.size()) return pushState();
    QSet<QString> changed;
    for (const auto &item:originals) changed.insert(item.id);
    for (qsizetype i=0;i<items.size();++i) {
        const auto &item=items.at(i);
        if (array.at(i).toObject().value("id").toString()!=item.id) return pushState();
        if (changed.contains(item.id)) array[i]=item.toJson(false);
    }
    QJsonObject snapshot{{"items",array}};
    writeLayers(snapshot);
    appendSnapshot(withSelectionState(snapshot));
}

void Document::appendSnapshot(const QJsonObject &current)
{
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
