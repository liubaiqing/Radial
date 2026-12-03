#include "core/item.h"

#include <QFontMetricsF>
#include <QSvgRenderer>
#include <QJsonDocument>
#include <QTransform>
#include <cmath>

#include "geometry/session_symbols.h"
#include "services/formula.h"
#include "geometry/textbook.h"

namespace trace {

namespace {

// 箭头头部：以末段切线方向贴一个实心三角
QPainterPath arrowHead(const QPointF &tip, const QPointF &from, double length)
{
    const QPointF d = tip - from;
    const double norm = std::hypot(d.x(), d.y());
    if (norm < 1e-5)
        return {};
    const QPointF unit = d / norm;
    const QPointF side(-unit.y(), unit.x());
    const double len = qMin(length, norm * 0.9);
    const double half = len * 0.42;
    QPainterPath head;
    head.moveTo(tip);
    head.lineTo(tip - unit * len + side * half);
    head.lineTo(tip - unit * len - side * half);
    head.closeSubpath();
    return head;
}

} // namespace

QString kindName(Kind kind)
{
    switch (kind) {
    case Kind::Path: return QStringLiteral("path");
    case Kind::Curve: return QStringLiteral("curve");
    case Kind::Rect: return QStringLiteral("rect");
    case Kind::Ellipse: return QStringLiteral("ellipse");
    case Kind::Arrow: return QStringLiteral("arrow");
    case Kind::Text: return QStringLiteral("text");
    case Kind::Formula: return QStringLiteral("formula");
    case Kind::Symbol: return QStringLiteral("symbol");
    }
    return QStringLiteral("path");
}

Kind kindFromName(const QString &name)
{
    if (name == QLatin1String("curve")) return Kind::Curve;
    if (name == QLatin1String("rect")) return Kind::Rect;
    if (name == QLatin1String("ellipse")) return Kind::Ellipse;
    if (name == QLatin1String("arrow")) return Kind::Arrow;
    if (name == QLatin1String("text")) return Kind::Text;
    if (name == QLatin1String("formula")) return Kind::Formula;
    if (name == QLatin1String("symbol")) return Kind::Symbol;
    return Kind::Path;
}

QFont Item::resolvedFont() const
{
    QString family = QStringLiteral("Noto Sans SC");
    if (fontKey == QLatin1String("serif"))
        family = QStringLiteral("Instrument Serif");
    else if (fontKey == QLatin1String("mono"))
        family = QStringLiteral("IBM Plex Mono");
    else if (fontKey == QLatin1String("dm"))
        family = QStringLiteral("DM Sans");
    QFont font(family);
    font.setPixelSize(qMax(1.0, fontSize));
    font.setItalic(italic);
    if (width > 0 && stroke.alpha() > 0)
        font.setWeight(QFont::Normal);
    return font;
}

bool Item::isSessionSymbol() const
{
    return kind == Kind::Symbol && trace::isSessionSymbol(symbol);
}

QSizeF Item::sessionSymbolSize() const
{
    const QJsonObject entry = sessionSymbols().value(symbol).toObject();
    return QSizeF(entry.value(QStringLiteral("w")).toDouble(60) * size,
                  entry.value(QStringLiteral("h")).toDouble(55) * size);
}

QPainterPath Item::localPath() const
{
    QPainterPath path;
    if (isSessionSymbol()) {
        // 会话元件按整块矩形参与命中与包围盒，实际绘制走 QSvgRenderer
        const QSizeF box = sessionSymbolSize();
        path.addRect(QRectF(0, 0, box.width(), box.height()));
        return path;
    }
    switch (kind) {
    case Kind::Path: {
        QPolygonF poly = points;
        if (poly.size() < 2)
            poly = {QPointF(0, 0), QPointF(60, 0)};
        path.addPolygon(poly);
        break;
    }
    case Kind::Curve: {
        const QPointF end = points.isEmpty() ? QPointF(80, 0) : points.first();
        path.moveTo(0, 0);
        path.quadTo(ctrl, end);
        break;
    }
    case Kind::Rect:
        path.addRect(QRectF(0, 0, w, h));
        break;
    case Kind::Ellipse:
        path.addEllipse(QRectF(0, 0, w, h));
        break;
    case Kind::Arrow: {
        const QPointF a = points.size() > 0 ? points.at(0) : QPointF(0, 0);
        const QPointF b = points.size() > 1 ? points.at(1) : QPointF(120, 0);
        path.moveTo(a);
        path.lineTo(b);
        break;
    }
    case Kind::Symbol: {
        const QJsonObject master = masters().value(symbol).toObject();
        QPainterPath ink;
        readMasters(master.value(QStringLiteral("parts")).toArray(), size, path, ink);
        path.addPath(ink);
        break;
    }
    case Kind::Text:
    case Kind::Formula:
        break;
    }
    return path;
}

QPainterPath Item::localInk() const
{
    QPainterPath ink;
    if (kind == Kind::Symbol) {
        QPainterPath outline;
        const QJsonObject master = masters().value(symbol).toObject();
        readMasters(master.value(QStringLiteral("parts")).toArray(), size, outline, ink);
    } else if (kind == Kind::Arrow) {
        const QPointF a = points.size() > 0 ? points.at(0) : QPointF(0, 0);
        const QPointF b = points.size() > 1 ? points.at(1) : QPointF(120, 0);
        const double len = std::hypot(b.x() - a.x(), b.y() - a.y());
        ink = arrowHead(b, a, qMin(13.0, len * 0.32));
        if (flipX)
            ink = QTransform().scale(-1, 1).map(ink);
    }
    return ink;
}

QPainterPath Item::scenePath() const
{
    QTransform transform;
    transform.translate(pos.x(), pos.y());
    if (flipX)
        transform.scale(-1, 1);
    return transform.map(localPath());
}

static QRectF expandForStroke(const QRectF &rect, double width)
{
    const double pad = width / 2 + 1;
    return rect.adjusted(-pad, -pad, pad, pad);
}

QRectF Item::localBounds() const
{
    if (kind == Kind::Formula) {
        QSvgRenderer *renderer = FormulaService::instance().renderer(text, stroke, fontSize);
        if (renderer && renderer->isValid()) {
            const QSizeF box = renderer->viewBoxF().size().scaled(QSizeF(4000, fontSize * 1.55),
                                                                  Qt::KeepAspectRatio);
            return QRectF(0, -box.height(), box.width(), box.height());
        }
    }
    if (kind == Kind::Text || kind == Kind::Formula) {
        const QFontMetricsF metrics(resolvedFont());
        const QRectF rect = metrics.boundingRect(QRectF(0, 0, 100000, 100000), Qt::AlignLeft | Qt::AlignTop, text.isEmpty() ? QStringLiteral(" ") : text);
        return QRectF(0, 0, qMax(1.0, rect.width()), qMax(1.0, metrics.height()));
    }
    const QRectF bounds = localPath().boundingRect();
    return bounds.isEmpty() ? QRectF(0, 0, 1, 1) : expandForStroke(bounds, width);
}

QRectF Item::sceneBounds() const
{
    const QRectF local = localBounds();
    const double left = flipX ? -local.right() : local.left();
    const double right = flipX ? -local.left() : local.right();
    return QRectF(pos.x() + left, pos.y() + local.top(), right - left, local.height());
}

QRectF Item::selectionBounds() const
{
    if (clip.isEmpty())
        return sceneBounds();

    // 切割后的裁剪域可能远大于图形本身，取与图形包围盒的交集
    QRectF clipBox;
    for (const QPointF &point : clip)
        clipBox = clipBox.isNull() ? QRectF(point, QSizeF(0.01, 0.01)) : clipBox.united(QRectF(point, QSizeF(0.01, 0.01)));

    QRectF local = localBounds();
    const QRectF clipped = local.intersected(clipBox);
    if (clipped.width() > 0 && clipped.height() > 0)
        local = clipped;

    const double left = flipX ? -local.right() : local.left();
    const double right = flipX ? -local.left() : local.right();
    return QRectF(pos.x() + left, pos.y() + local.top(), right - left, local.height());
}

QString Item::label() const
{
    if (kind == Kind::Symbol)
        return symbol.isEmpty() ? QStringLiteral("元件") : symbol;
    if (kind == Kind::Text || kind == Kind::Formula)
        return text.isEmpty() ? QStringLiteral("文字") : text.left(12);
    switch (kind) {
    case Kind::Rect: return QStringLiteral("矩形");
    case Kind::Ellipse: return QStringLiteral("椭圆");
    case Kind::Arrow: return QStringLiteral("箭头");
    case Kind::Curve: return QStringLiteral("曲线");
    default: return QStringLiteral("路径");
    }
}

QJsonObject Item::toJson(bool withSelection) const
{
    QJsonObject object;
    object[QStringLiteral("id")] = id;
    object[QStringLiteral("type")] = kindName(kind);
    object[QStringLiteral("x")] = pos.x();
    object[QStringLiteral("y")] = pos.y();
    if (kind == Kind::Rect || kind == Kind::Ellipse) {
        object[QStringLiteral("w")] = w;
        object[QStringLiteral("h")] = h;
    }
    if (!points.isEmpty()) {
        QJsonArray array;
        for (const QPointF &point : points)
            array.append(QJsonArray{point.x(), point.y()});
        object[QStringLiteral("points")] = array;
    }
    if (kind == Kind::Curve)
        object[QStringLiteral("quad")] = QJsonArray{ctrl.x(), ctrl.y()};
    if (kind == Kind::Symbol) {
        object[QStringLiteral("symbol")] = symbol;
        object[QStringLiteral("size")] = size;
        if (!qFuzzyCompare(cap, 12.0) || !qFuzzyCompare(height, 100.0) || !qFuzzyCompare(opening, 32.0)
            || expression != QLatin1String("sin(x)") || xmin != -5 || xmax != 5) {
            object[QStringLiteral("cap")] = cap;
            object[QStringLiteral("height")] = height;
            object[QStringLiteral("opening")] = opening;
            object[QStringLiteral("expression")] = expression;
            object[QStringLiteral("xmin")] = xmin;
            object[QStringLiteral("xmax")] = xmax;
        }
    }
    if (!text.isEmpty())
        object[QStringLiteral("text")] = text;
    if (kind == Kind::Text || kind == Kind::Formula) {
        object[QStringLiteral("font")] = fontKey;
        object[QStringLiteral("size")] = fontSize;
        if (italic)
            object[QStringLiteral("italic")] = true;
        if (spacing > 0)
            object[QStringLiteral("spacing")] = spacing;
    }
    object[QStringLiteral("stroke")] = stroke.name(QColor::HexRgb);
    if (isFilled())
        object[QStringLiteral("fill")] = fill.name(QColor::HexArgb);
    object[QStringLiteral("width")] = width;
    if (flipX)
        object[QStringLiteral("flip")] = true;
    object[QStringLiteral("z")] = z;
    if (!group.isEmpty())
        object[QStringLiteral("group")] = group;
    if (!clip.isEmpty()) {
        QJsonArray array;
        for (const QPointF &point : clip)
            array.append(QJsonArray{point.x(), point.y()});
        object[QStringLiteral("clip")] = array;
    }
    if (!startId.isEmpty() || !endId.isEmpty()) {
        object[QStringLiteral("startId")] = startId;
        object[QStringLiteral("endId")] = endId;
        object[QStringLiteral("startAnchor")] = QJsonArray{startAnchor.x(), startAnchor.y()};
        object[QStringLiteral("endAnchor")] = QJsonArray{endAnchor.x(), endAnchor.y()};
    }
    if (withSelection)
        object[QStringLiteral("selected")] = selected;
    return object;
}

Item Item::fromJson(const QJsonObject &object)
{
    Item item;
    item.id = object.value(QStringLiteral("id")).toString();
    const QString type = object.value(QStringLiteral("type")).toString();
    if (masters().contains(type)) {
        item.kind = Kind::Symbol;
        item.symbol = type;
    } else {
        item.kind = kindFromName(type);
        item.symbol = object.value(QStringLiteral("symbol")).toString();
    }
    item.pos = QPointF(object.value(QStringLiteral("x")).toDouble(),
                       object.value(QStringLiteral("y")).toDouble());
    item.w = object.value(QStringLiteral("w")).toDouble();
    item.h = object.value(QStringLiteral("h")).toDouble();
    for (const QJsonValue &value : object.value(QStringLiteral("points")).toArray()) {
        const QJsonArray pair = value.toArray();
        if (pair.size() == 2)
            item.points.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
    }
    const QJsonArray quad = object.value(QStringLiteral("quad")).toArray();
    if (quad.size() == 2)
        item.ctrl = QPointF(quad.at(0).toDouble(), quad.at(1).toDouble());
    item.size = object.value(QStringLiteral("size")).toDouble(1.0);
    item.text = object.value(QStringLiteral("text")).toString();
    item.fontKey = object.value(QStringLiteral("font")).toString(QStringLiteral("sans"));
    item.fontSize = object.value(QStringLiteral("size")).toDouble(20.0);
    item.italic = object.value(QStringLiteral("italic")).toBool();
    item.spacing = object.value(QStringLiteral("spacing")).toDouble();
    if (object.contains(QStringLiteral("stroke")))
        item.stroke = QColor(object.value(QStringLiteral("stroke")).toString());
    if (object.contains(QStringLiteral("fill")))
        item.fill = QColor(object.value(QStringLiteral("fill")).toString());
    item.width = object.value(QStringLiteral("width")).toDouble(1.7);
    item.flipX = object.value(QStringLiteral("flip")).toBool();
    item.z = object.value(QStringLiteral("z")).toInt();
    item.group = object.value(QStringLiteral("group")).toString();
    for (const QJsonValue &value : object.value(QStringLiteral("clip")).toArray()) {
        const QJsonArray pair = value.toArray();
        if (pair.size() == 2)
            item.clip.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
    }
    item.cap = object.value(QStringLiteral("cap")).toDouble(12.0);
    item.height = object.value(QStringLiteral("height")).toDouble(100.0);
    item.opening = object.value(QStringLiteral("opening")).toDouble(32.0);
    item.expression = object.value(QStringLiteral("expression")).toString(QStringLiteral("sin(x)"));
    item.xmin = object.value(QStringLiteral("xmin")).toDouble(-5.0);
    item.xmax = object.value(QStringLiteral("xmax")).toDouble(5.0);
    item.startId = object.value(QStringLiteral("startId")).toString();
    item.endId = object.value(QStringLiteral("endId")).toString();
    const QJsonArray start = object.value(QStringLiteral("startAnchor")).toArray();
    if (start.size() == 2)
        item.startAnchor = QPointF(start.at(0).toDouble(), start.at(1).toDouble());
    const QJsonArray end = object.value(QStringLiteral("endAnchor")).toArray();
    if (end.size() == 2)
        item.endAnchor = QPointF(end.at(0).toDouble(), end.at(1).toDouble());
    item.selected = object.value(QStringLiteral("selected")).toBool();
    return item;
}

} // namespace trace
