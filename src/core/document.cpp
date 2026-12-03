#include "core/document.h"

#include <QJsonDocument>
#include <QPainterPathStroker>
#include <QHash>
#include <QSvgRenderer>

#include "geometry/session_symbols.h"
#include "services/formula.h"
#include <QTransform>
#include <QUuid>
#include <algorithm>

namespace trace {

namespace {
constexpr int kHistoryLimit = 60;
const QColor kSelectColor(QStringLiteral("#825ED5"));
const QColor kHandleColor(QStringLiteral("#7653C5"));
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
        if (item.kind == Kind::Text || item.kind == Kind::Formula) {
            if (item.sceneBounds().adjusted(-2, -2, 2, 2).contains(point))
                hits.append(item.id);
            continue;
        }
        QPainterPathStroker stroker;
        stroker.setWidth(qMax(8.0, item.width + tolerance * 2));
        const QPainterPath hitArea = stroker.createStroke(item.scenePath());
        if (hitArea.contains(point) || item.scenePath().contains(point))
            hits.append(item.id);
        else if (item.isFilled() && item.scenePath().contains(point))
            hits.append(item.id);
    }
    return hits;
}

QString Document::nextId()
{
    QString candidate;
    do {
        candidate = QStringLiteral("o%1").arg(m_serial++);
    } while (find(candidate) != nullptr);
    return candidate;
}

void Document::refreshZ()
{
    for (int i = 0; i < items.size(); ++i)
        items[i].z = i;
}

void Document::moveToTop(const QVector<QString> &ids)
{
    QVector<Item> moving, rest;
    for (const Item &item : items)
        (ids.contains(item.id) ? moving : rest).append(item);
    items = rest + moving;
    refreshZ();
}

void Document::moveToBottom(const QVector<QString> &ids)
{
    QVector<Item> moving, rest;
    for (const Item &item : items)
        (ids.contains(item.id) ? moving : rest).append(item);
    items = moving + rest;
    refreshZ();
}

void Document::raise(const QVector<QString> &ids)
{
    const int count = items.size();
    for (int i = count - 2; i >= 0; --i) {
        if (ids.contains(items.at(i).id) && !ids.contains(items.at(i + 1).id))
            items.swapItemsAt(i, i + 1);
    }
    refreshZ();
}

void Document::lower(const QVector<QString> &ids)
{
    const int count = items.size();
    for (int i = 1; i < count; ++i) {
        if (ids.contains(items.at(i).id) && !ids.contains(items.at(i - 1).id))
            items.swapItemsAt(i, i - 1);
    }
    refreshZ();
}

// ---------------------------------------------------------------- 编辑

Item &Document::add(Item item)
{
    if (item.id.isEmpty())
        item.id = nextId();
    item.selected = false;
    items.append(item);
    refreshZ();
    return items.last();
}

void Document::remove(const QString &id)
{
    const int index = indexOf(id);
    if (index < 0)
        return;
    items.removeAt(index);
    selection.remove(id);
    refreshZ();
}

void Document::setSelection(const QVector<QString> &ids)
{
    selection.clear();
    for (Item &item : items) {
        item.selected = ids.contains(item.id);
        if (item.selected)
            selection.insert(item.id);
    }
}

void Document::toggleSelection(const QString &id)
{
    for (Item &item : items) {
        if (item.id != id)
            continue;
        item.selected = !item.selected;
        if (item.selected)
            selection.insert(id);
        else
            selection.remove(id);
    }
}

QStringList Document::groupSelected()
{
    QStringList ids;
    const QString group = QUuid::createUuid().toString(QUuid::WithoutBraces);
    for (Item &item : items) {
        if (!item.selected)
            continue;
        item.group = group;
        ids.append(item.id);
    }
    return ids;
}

QString Document::ungroupSelected()
{
    QString group;
    for (Item &item : items) {
        if (!item.selected)
            continue;
        if (group.isEmpty())
            group = item.group;
        item.group.clear();
    }
    return group;
}

void Document::clearSelection()
{
    for (Item &item : items)
        item.selected = false;
    selection.clear();
}

// ---------------------------------------------------------------- 绘制

void Document::paint(QPainter *painter, bool withSelection) const
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    for (const Item &item : items)
        paintItem(painter, item);

    if (!withSelection)
        return;

    for (const Item &item : items) {
        if (!item.selected)
            continue;
        const QRectF box = item.selectionBounds().adjusted(-3, -3, 3, 3);
        QPen pen(kSelectColor, 1, Qt::DashLine);
        pen.setDashPattern({4, 3});
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(box);
        painter->setPen(QPen(kHandleColor, 1));
        painter->setBrush(Qt::white);
        const QVector<QPointF> handles{
            box.topLeft(), QPointF(box.center().x(), box.top()), box.topRight(),
            QPointF(box.right(), box.center().y()), box.bottomRight(),
            QPointF(box.center().x(), box.bottom()), box.bottomLeft(),
            QPointF(box.left(), box.center().y())};
        for (const QPointF &handle : handles)
            painter->drawRect(QRectF(handle.x() - 3, handle.y() - 3, 6, 6));
    }
}

namespace {

QSvgRenderer *sessionRenderer(const QString &name)
{
    static QHash<QString, QSvgRenderer *> cache;
    auto it = cache.constFind(name);
    if (it != cache.constEnd())
        return it.value();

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
        const QString fill = part.value(QStringLiteral("fill")).toString();
        svg += fill.isEmpty() ? QStringLiteral(" fill=\"none\"")
                              : QStringLiteral(" fill=\"%1\"").arg(fill);
        const QString stroke = part.value(QStringLiteral("stroke")).toString();
        if (!stroke.isEmpty())
            svg += QStringLiteral(" stroke=\"%1\"").arg(stroke);
        const double width = part.value(QStringLiteral("w")).toDouble(0);
        if (width > 0)
            svg += QStringLiteral(" stroke-width=\"%1\"").arg(width);
        const QString dash = part.value(QStringLiteral("dash")).toString();
        if (!dash.isEmpty())
            svg += QStringLiteral(" stroke-dasharray=\"%1\"").arg(dash);
        svg += QStringLiteral("/>");
    }
    svg += QStringLiteral("</svg>");

    auto *renderer = new QSvgRenderer(svg.toUtf8());
    cache.insert(name, renderer);
    return renderer;
}

} // namespace

void Document::paintItem(QPainter *painter, const Item &item) const
{
    painter->save();
    painter->translate(item.pos);
    if (item.flipX)
        painter->scale(-1, 1);

    if (item.isSessionSymbol()) {
        const QSizeF box = item.sessionSymbolSize();
        sessionRenderer(item.symbol)->render(painter, QRectF(QPointF(0, 0), box));
        painter->restore();
        return;
    }

    if (item.kind == Kind::Text) {
        painter->setPen(QPen(item.stroke));
        painter->setFont(item.resolvedFont());
        const QFontMetricsF metrics(item.resolvedFont());
        painter->drawText(QPointF(0, metrics.ascent()), item.text);
        painter->restore();
        return;
    }

    if (item.kind == Kind::Formula) {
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

    if (!item.clip.isEmpty()) {
        QPainterPath clipPath;
        clipPath.addPolygon(QPolygonF(item.clip));
        clipPath.closeSubpath();
        painter->setClipPath(clipPath, Qt::IntersectClip);
    }

    QPen pen(item.stroke, item.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(item.isFilled() ? QBrush(item.fill) : Qt::NoBrush);
    const QPainterPath path = item.localPath();
    painter->drawPath(path);

    const QPainterPath ink = item.localInk();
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
    object[QStringLiteral("version")] = 2;
    object[QStringLiteral("board")] = QJsonObject{{QStringLiteral("w"), board.width()},
                                                 {QStringLiteral("h"), board.height()}};
    object[QStringLiteral("items")] = array;
    object[QStringLiteral("artboards")] = artboards;
    return object;
}

void Document::fromJson(const QJsonObject &object)
{
    items.clear();
    selection.clear();
    artboards = object.value(QStringLiteral("artboards")).toArray();
    const QJsonObject boardObject = object.value(QStringLiteral("board")).toObject();
    if (!boardObject.isEmpty()) {
        board.setWidth(boardObject.value(QStringLiteral("w")).toDouble(900));
        board.setHeight(boardObject.value(QStringLiteral("h")).toDouble(520));
        board.moveTopLeft(QPointF(0, 0));
    }
    for (const QJsonValue &value : object.value(QStringLiteral("items")).toArray()) {
        Item item = Item::fromJson(value.toObject());
        if (item.id.isEmpty())
            item.id = nextId();
        if (item.selected)
            selection.insert(item.id);
        items.append(item);
    }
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
    return QJsonObject{{QStringLiteral("items"), toJson(true).value(QStringLiteral("items"))},
                       {QStringLiteral("selection"), selectionJson()}};
}

void Document::load(const QJsonObject &state)
{
    fromJson(QJsonObject{{QStringLiteral("items"), state.value(QStringLiteral("items"))}});
    QVector<QString> ids;
    for (const QJsonValue &value : state.value(QStringLiteral("selection")).toArray())
        ids.append(value.toString());
    setSelection(ids);
}

void Document::pushState()
{
    const QJsonObject current = state();
    if (m_cursor >= 0 && m_cursor < m_history.size()) {
        // 只有选择变化时不产生新步骤，只刷新当前状态里的选择集
        if (m_history.at(m_cursor).value(QStringLiteral("items")) == current.value(QStringLiteral("items"))) {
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
