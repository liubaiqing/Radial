#include "qmlapi/backend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPdfWriter>
#include <QPageSize>
#include <QSvgGenerator>
#include <QtMath>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLineF>
#include <QStandardPaths>
#include <QPainterPath>
#include <QPolygonF>

#include "geometry/session_symbols.h"
#include "geometry/textbook.h"

namespace trace {

namespace {

void applyFields(Item &item, const QVariantMap &request)
{
    if (request.contains(QStringLiteral("x")))
        item.pos.setX(request.value(QStringLiteral("x")).toDouble());
    if (request.contains(QStringLiteral("y")))
        item.pos.setY(request.value(QStringLiteral("y")).toDouble());
    if (request.contains(QStringLiteral("w")))
        item.w = request.value(QStringLiteral("w")).toDouble();
    if (request.contains(QStringLiteral("h")))
        item.h = request.value(QStringLiteral("h")).toDouble();
    if (request.contains(QStringLiteral("points"))) {
        item.points.clear();
        for (const QVariant &value : request.value(QStringLiteral("points")).toList()) {
            const QVariantList pair = value.toList();
            if (pair.size() == 2)
                item.points.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
        }
    }
    if (request.contains(QStringLiteral("quad"))) {
        const QVariantList pair = request.value(QStringLiteral("quad")).toList();
        if (pair.size() == 2)
            item.ctrl = QPointF(pair.at(0).toDouble(), pair.at(1).toDouble());
    }
    if (request.contains(QStringLiteral("text")))
        item.text = request.value(QStringLiteral("text")).toString();
    if (request.contains(QStringLiteral("size"))) {
        const double value = request.value(QStringLiteral("size")).toDouble();
        if (item.kind == Kind::Text || item.kind == Kind::Formula)
            item.fontSize = value;
        else
            item.size = value;
    }
    if (request.contains(QStringLiteral("mode"))) {
        const QString mode = request.value(QStringLiteral("mode")).toString();
        if (mode == QLatin1String("formula"))
            item.kind = Kind::Formula;
        else if (mode == QLatin1String("text"))
            item.kind = Kind::Text;
    }
    if (request.contains(QStringLiteral("font")))
        item.fontKey = request.value(QStringLiteral("font")).toString();
    if (request.contains(QStringLiteral("italic")))
        item.italic = request.value(QStringLiteral("italic")).toBool();
    if (request.contains(QStringLiteral("spacing")))
        item.spacing = request.value(QStringLiteral("spacing")).toDouble();
    if (request.contains(QStringLiteral("stroke")))
        item.stroke = QColor(request.value(QStringLiteral("stroke")).toString());
    if (request.contains(QStringLiteral("fill"))) {
        const QString fill = request.value(QStringLiteral("fill")).toString();
        item.fill = (fill.isEmpty() || fill == QLatin1String("none")) ? QColor(Qt::transparent) : QColor(fill);
    }
    if (request.contains(QStringLiteral("width")))
        item.width = qBound(0.0, request.value(QStringLiteral("width")).toDouble(), 40.0);
    if (request.contains(QStringLiteral("flip")))
        item.flipX = request.value(QStringLiteral("flip")).toBool();
    if (request.contains(QStringLiteral("z")))
        item.z = request.value(QStringLiteral("z")).toInt();
    if (request.contains(QStringLiteral("group")))
        item.group = request.value(QStringLiteral("group")).toString();
    if (request.contains(QStringLiteral("startId")))
        item.startId = request.value(QStringLiteral("startId")).toString();
    if (request.contains(QStringLiteral("endId")))
        item.endId = request.value(QStringLiteral("endId")).toString();
}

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

QString prettyColor(const QColor &color)
{
    return color.alpha() == 0 ? QStringLiteral("无") : color.name(QColor::HexRgb).toUpper();
}

} // namespace

Backend::Backend(QObject *parent)
    : QObject(parent)
{
    m_document.resetHistory();
    m_draftTimer = new QTimer(this);
    m_draftTimer->setSingleShot(true);
    m_draftTimer->setInterval(600);
    connect(m_draftTimer, &QTimer::timeout, this, [this] { saveTo(draftPath()); });
    connect(this, &Backend::changed, this, &Backend::scheduleDraftSave);
}

QString Backend::draftPath() const
{
    const QString override = qEnvironmentVariable("SCISKETCH_DATA_DIR");
    const QString dir = override.isEmpty()
                            ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                            : override;
    QDir().mkpath(dir);
    return dir + QStringLiteral("/draft.trace");
}

QUrl Backend::draftUrl() const
{
    return QUrl::fromLocalFile(draftPath());
}

void Backend::scheduleDraftSave()
{
    if (m_draftTimer)
        m_draftTimer->start();
}

bool Backend::openFile(const QUrl &url)
{
    return openFrom(url.toLocalFile());
}

bool Backend::saveFile(const QUrl &url)
{
    return saveTo(url.toLocalFile());
}

bool Backend::exportFile(const QUrl &url, const QString &scope, int dpi)
{
    return exportTo(url.toLocalFile(), scope, dpi, false);
}

void Backend::newDocument()
{
    command(QVariantMap{{QStringLiteral("op"), QStringLiteral("new")}});
}

bool Backend::restoreDraft()
{
    if (!QFileInfo::exists(draftPath()))
        return false;
    return openFrom(draftPath());
}

QStringList Backend::examples() const
{
    const QString deployed = QCoreApplication::applicationDirPath() + QStringLiteral("/examples");
    const QString source = QStringLiteral(TRACE_SOURCE_DIR) + QStringLiteral("/examples");
    const QString dir = QFileInfo::exists(deployed) ? deployed : source;
    QStringList names;
    for (const QFileInfo &info : QDir(dir).entryInfoList({QStringLiteral("*.trace")}, QDir::Files, QDir::Name))
        names.append(info.completeBaseName());
    return names;
}

bool Backend::openExample(const QString &name)
{
    const QString deployed = QCoreApplication::applicationDirPath() + QStringLiteral("/examples/");
    const QString source = QStringLiteral(TRACE_SOURCE_DIR) + QStringLiteral("/examples/");
    for (const QString &prefix : {deployed, source}) {
        const QString path = prefix + name + QStringLiteral(".trace");
        if (QFileInfo::exists(path))
            return openFrom(path);
    }
    return false;
}

void Backend::setHint(const QString &hint)
{
    if (m_hint == hint)
        return;
    m_hint = hint;
    emit hintChanged();
}

QString Backend::selectionLabel() const
{
    const int count = m_document.selection.size();
    if (count == 0)
        return QStringLiteral("未选择对象");
    if (count > 1)
        return QStringLiteral("%1 个图形").arg(count);
    for (const Item &item : m_document.items)
        if (item.selected)
            return item.label();
    return QStringLiteral("未选择对象");
}

QString Backend::selectionSize() const
{
    if (m_document.selection.isEmpty())
        return QString();
    const QRectF box = m_document.selectionBounds();
    return QStringLiteral("%1 × %2 px").arg(qRound(box.width())).arg(qRound(box.height()));
}

QString Backend::selectionStroke() const
{
    for (const Item &item : m_document.items)
        if (item.selected)
            return prettyColor(item.stroke);
    return QString();
}

QString Backend::selectionFill() const
{
    for (const Item &item : m_document.items)
        if (item.selected)
            return prettyColor(item.fill);
    return QString();
}

QVariantMap Backend::finishOk(const QString &hint)
{
    if (!hint.isEmpty())
        setHint(hint);
    m_document.refreshZ();
    m_document.pushState();
    emit changed();
    return QVariantMap{{QStringLiteral("ok"), true}};
}

QVariantMap Backend::applyAdd(const QVariantMap &request, bool takeSnapshot)
{
    const QString type = request.value(QStringLiteral("type")).toString();
    Item item;
    if (masters().contains(type) || isSessionSymbol(type)) {
        item.kind = Kind::Symbol;
        item.symbol = type;
    } else if (request.contains(QStringLiteral("symbol"))) {
        item.kind = Kind::Symbol;
        item.symbol = request.value(QStringLiteral("symbol")).toString();
    } else {
        item.kind = kindFromName(type);
    }
    if (item.kind == Kind::Symbol && item.symbol.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("缺少元件名")}};

    item.id = request.value(QStringLiteral("id")).toString();
    if (!item.id.isEmpty() && m_document.find(item.id))
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("重复的对象 ID")}};

    if (item.kind == Kind::Text || item.kind == Kind::Formula)
        item.stroke = QColor(QStringLiteral("#233454"));
    if (item.kind == Kind::Rect || item.kind == Kind::Ellipse)
        item.fill = QColor(QStringLiteral("#E8DEF9"));

    applyFields(item, request);
    Q_UNUSED(takeSnapshot)
    Item &created = m_document.add(item);
    m_document.setSelection({created.id});
    return QVariantMap{{QStringLiteral("ok"), true},
                       {QStringLiteral("id"), created.id}};
}

QVariantMap Backend::applyUpdate(const QVariantMap &request)
{
    const QString id = request.value(QStringLiteral("id")).toString();
    Item *item = m_document.find(id);
    if (!item)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("未知对象 ID：%1").arg(id)}};
    applyFields(*item, request);
    return QVariantMap{{QStringLiteral("ok"), true}};
}

QVariantMap Backend::command(const QVariantMap &request)
{
    const QString op = request.value(QStringLiteral("op")).toString();

    if (op == QLatin1String("batch")) {
        const QJsonArray commands = QJsonDocument::fromVariant(request.value(QStringLiteral("commands"))).array();
        if (commands.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("缺少批量命令")}};
        const QJsonObject before = m_document.state();
        QVariantList results;
        int index = 0;
        for (const QJsonValue &value : commands) {
            const QVariantMap sub = value.toObject().toVariantMap();
            const QVariantMap result = command(sub);
            if (!result.value(QStringLiteral("ok")).toBool()) {
                m_document.load(before);
                m_document.pushState();
                QVariantMap failure = result;
                failure[QStringLiteral("index")] = index;
                emit changed();
                return failure;
            }
            results.append(result);
            ++index;
        }
        return finishOk(QStringLiteral("已应用 %1 条编辑").arg(commands.size()));
    }

    if (op == QLatin1String("add")) {
        const QVariantMap result = applyAdd(request, true);
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        const QString id = result.value(QStringLiteral("id")).toString();
        QVariantMap reply = finishOk(QStringLiteral("已添加 %1").arg(id));
        reply[QStringLiteral("id")] = id;
        if (const Item *item = m_document.find(id))
            reply[QStringLiteral("item")] = item->toJson(true).toVariantMap();
        return reply;
    }
    if (op == QLatin1String("select")) {
        const QStringList ids = request.value(QStringLiteral("ids")).toStringList();
        if (request.value(QStringLiteral("clear")).toBool())
            m_document.clearSelection();
        if (!ids.isEmpty())
            m_document.setSelection(ids);
        else if (request.contains(QStringLiteral("id")))
            m_document.setSelection({request.value(QStringLiteral("id")).toString()});
        emit changed();
        return QVariantMap{{QStringLiteral("ok"), true}};
    }
    if (op == QLatin1String("update")) {
        const QVariantMap result = applyUpdate(request);
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        return finishOk(QStringLiteral("已修改"));
    }
    if (op == QLatin1String("remove")) {
        for (const QString &id : request.value(QStringLiteral("ids")).toStringList())
            m_document.remove(id);
        if (request.contains(QStringLiteral("id")))
            m_document.remove(request.value(QStringLiteral("id")).toString());
        return finishOk(QStringLiteral("已删除"));
    }
    if (op == QLatin1String("undo")) {
        if (m_document.undo()) {
            emit changed();
            return QVariantMap{{QStringLiteral("ok"), true}};
        }
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有可撤销的操作")}};
    }
    if (op == QLatin1String("redo")) {
        if (m_document.redo()) {
            emit changed();
            return QVariantMap{{QStringLiteral("ok"), true}};
        }
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有可重做的操作")}};
    }
    if (op == QLatin1String("layer")) {
        const QString mode = request.value(QStringLiteral("mode")).toString();
        QStringList ids = request.value(QStringLiteral("ids")).toStringList();
        if (ids.isEmpty()) {
            for (const Item &item : m_document.items)
                if (item.selected)
                    ids.append(item.id);
        }
        if (mode == QLatin1String("front"))
            m_document.moveToTop(ids);
        else if (mode == QLatin1String("back"))
            m_document.moveToBottom(ids);
        else if (mode == QLatin1String("up"))
            m_document.raise(ids);
        else
            m_document.lower(ids);
        return finishOk(QStringLiteral("已调整叠放顺序"));
    }
    if (op == QLatin1String("align")) {
        const QString axis = request.value(QStringLiteral("axis"), QStringLiteral("left")).toString();
        const bool center = axis == QLatin1String("center");
        const QRectF box = m_document.selectionBounds();
        for (Item &item : m_document.items) {
            if (!item.selected)
                continue;
            const QRectF bounds = item.selectionBounds();
            const double target = center ? m_document.board.center().x() : m_document.board.left();
            const double delta = center ? target - bounds.center().x() : target - bounds.left();
            item.pos.setX(item.pos.x() + delta);
        }
        Q_UNUSED(box)
        return finishOk(QStringLiteral("已对齐"));
    }
    if (op == QLatin1String("copy")) {
        const double dx = request.value(QStringLiteral("dx"), 16).toDouble();
        const double dy = request.value(QStringLiteral("dy"), 16).toDouble();
        QVector<Item> copies;
        for (const Item &item : m_document.items) {
            if (!item.selected)
                continue;
            Item copy = item;
            copy.id = m_document.nextId();
            copy.pos += QPointF(dx, dy);
            copy.selected = false;
            copies.append(copy);
        }
        if (copies.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有选中对象")}};
        QVector<QString> ids;
        for (const Item &copy : copies)
            ids.append(m_document.add(copy).id);
        m_document.setSelection(ids);
        return finishOk(QStringLiteral("已复制 %1 个图形").arg(ids.size()));
    }
    if (op == QLatin1String("flip")) {
        const QRectF box = m_document.selectionBounds();
        for (Item &item : m_document.items) {
            if (!item.selected)
                continue;
            const QRectF bounds = item.selectionBounds();
            const double mirrored = box.left() + box.width() - (bounds.left() - box.left()) - bounds.width();
            item.flipX = !item.flipX;
            item.pos.setX(item.pos.x() + (mirrored - bounds.left()));
        }
        return finishOk(QStringLiteral("已水平翻转"));
    }
    if (op == QLatin1String("cut")) {
        const QPointF a(request.value(QStringLiteral("x1")).toDouble(),
                        request.value(QStringLiteral("y1")).toDouble());
        const QPointF b(request.value(QStringLiteral("x2")).toDouble(),
                        request.value(QStringLiteral("y2")).toDouble());
        if (QLineF(a, b).length() < 4)
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("切割线太短")}};

        const QRectF box = m_document.board.adjusted(-2000, -2000, 2000, 2000);
        const QVector<QPointF> frame{box.topLeft(), box.topRight(), box.bottomRight(), box.bottomLeft()};

        QVector<Item> halves;
        QVector<QString> removed;
        for (const Item &item : m_document.items) {
            if (!item.selected || item.kind == Kind::Text || item.kind == Kind::Formula)
                continue;
            const QRectF bounds = item.sceneBounds();
            const bool crosses = lineSide(bounds.topLeft(), a, b) * lineSide(bounds.bottomRight(), a, b) < 0
                                 || lineSide(bounds.topRight(), a, b) * lineSide(bounds.bottomLeft(), a, b) < 0;
            if (!crosses)
                continue;

            for (int side = 0; side < 2; ++side) {
                QVector<QPointF> polygon = clipHalfPlane(frame, a, b, side == 0);
                if (polygon.size() < 3)
                    continue;
                Item half = item;
                half.id = QString();
                half.selected = false;
                half.clip.clear();
                for (const QPointF &point : polygon) {
                    const double lx = (point.x() - item.pos.x()) * (item.flipX ? -1 : 1);
                    const double ly = point.y() - item.pos.y();
                    half.clip.append(QPointF(lx, ly));
                }
                halves.append(half);
            }
            removed.append(item.id);
        }

        if (halves.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("切割线没有穿过所选图形")}};

        for (const QString &id : removed)
            m_document.remove(id);
        QVector<QString> ids;
        for (const Item &half : halves)
            ids.append(m_document.add(half).id);
        m_document.setSelection(ids);
        return finishOk(QStringLiteral("已沿直线切割，两侧可分别移动"));
    }

    if (op == QLatin1String("list")) {
        QVariantList list;
        for (const Item &item : m_document.items)
            list.append(item.toJson(true).toVariantMap());
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("items"), list},
                           {QStringLiteral("artboards"), m_document.artboards.toVariantList()},
                           {QStringLiteral("board"), QVariantMap{{QStringLiteral("w"), boardWidth()}, {QStringLiteral("h"), boardHeight()}}}};
    }
    if (op == QLatin1String("save")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        if (!saveTo(path))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("保存失败：%1").arg(path)}};
        m_documentName = QFileInfo(path).completeBaseName();
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已保存"));
    }
    if (op == QLatin1String("open")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        if (!openFrom(path))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("打开失败：%1").arg(path)}};
        m_documentName = QFileInfo(path).completeBaseName();
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已打开"));
    }
    if (op == QLatin1String("export")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        const QString scope = request.value(QStringLiteral("scope"), QStringLiteral("all")).toString();
        const int dpi = request.value(QStringLiteral("dpi"), 96).toInt();
        if (!exportTo(path, scope, dpi, false))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("导出失败：%1").arg(path)}};
        return finishOk(QStringLiteral("已导出"));
    }
    if (op == QLatin1String("new")) {
        m_document = Document();
        m_documentName = QStringLiteral("未命名研究");
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已新建"));
    }
    if (op == QLatin1String("group") || op == QLatin1String("ungroup")) {
        if (m_document.selection.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("请先选中对象")}};
        const QStringList ids = op == QLatin1String("group")
                                    ? m_document.groupSelected()
                                    : QStringList{m_document.ungroupSelected()};
        QVariantMap reply = finishOk(op == QLatin1String("group")
                                         ? QStringLiteral("已编组 %1 个对象").arg(ids.size())
                                         : QStringLiteral("已取消编组"));
        reply[QStringLiteral("ids")] = ids;
        return reply;
    }
    if (op == QLatin1String("artboard")) {
        if (request.contains(QStringLiteral("rect"))) {
            const QVariantList rect = request.value(QStringLiteral("rect")).toList();
            if (rect.size() != 4)
                return QVariantMap{{QStringLiteral("ok"), false},
                                   {QStringLiteral("error"), QStringLiteral("rect 需要 4 个数值")}};
            QJsonArray array;
            for (const QVariant &value : rect)
                array.append(value.toDouble());
            const QString name = request.value(QStringLiteral("name"),
                                               QStringLiteral("画板 %1").arg(m_document.artboards.size() + 1)).toString();
            m_document.artboards.append(QJsonObject{{QStringLiteral("name"), name},
                                                    {QStringLiteral("rect"), array}});
            QVariantMap reply = finishOk(QStringLiteral("已新建 %1").arg(name));
            reply[QStringLiteral("artboards")] = m_document.artboards.toVariantList();
            return reply;
        }
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("artboards"), m_document.artboards.toVariantList()}};
    }
    if (op == QLatin1String("help")) {
        QVariantMap categories;
        const QMap<QString, QStringList> groups = componentGroups();
        for (auto it = groups.begin(); it != groups.end(); ++it)
            categories.insert(it.key(), it.value());
        return QVariantMap{
            {QStringLiteral("ok"), true},
            {QStringLiteral("protocol"), 2},
            {QStringLiteral("application"), QStringLiteral("迹线 Trace")},
            {QStringLiteral("operations"), QStringLiteral(
                 "help list info get add update select remove batch undo redo layer align copy flip cut "
                 "group ungroup artboard save open export new")},
            {QStringLiteral("types"), QStringLiteral("path curve rect ellipse arrow text formula symbol")},
            {QStringLiteral("fields"), QStringLiteral(
                 "id type x y w h points quad text size font italic spacing stroke fill width flip z group "
                 "clip symbol startId endId startAnchor endAnchor mode")},
            {QStringLiteral("categories"), categories},
            {QStringLiteral("common"), commonComponents()},
            {QStringLiteral("board"), QVariantMap{{QStringLiteral("w"), boardWidth()}, {QStringLiteral("h"), boardHeight()}}},
            {QStringLiteral("export"), QStringLiteral("scope=all|selection|content, dpi, format by suffix")}};
    }
    if (op == QLatin1String("get")) {
        const QString id = request.value(QStringLiteral("id")).toString();
        const Item *item = m_document.find(id);
        if (!item)
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("未知对象 ID：%1").arg(id)}};
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("item"), item->toJson(true).toVariantMap()}};
    }
    if (op == QLatin1String("info")) {
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("count"), itemCount()},
                           {QStringLiteral("board"), QVariantMap{{QStringLiteral("w"), boardWidth()}, {QStringLiteral("h"), boardHeight()}}}};
    }

    return QVariantMap{{QStringLiteral("ok"), false},
                       {QStringLiteral("error"), QStringLiteral("未知操作：%1").arg(op)}};
}

QVariantList Backend::layerList() const
{
    QVariantList list;
    for (int i = m_document.items.size() - 1; i >= 0; --i) {
        const Item &item = m_document.items.at(i);
        list.append(QVariantMap{{QStringLiteral("id"), item.id},
                                {QStringLiteral("label"), item.label()},
                                {QStringLiteral("kind"), kindName(item.kind)},
                                {QStringLiteral("selected"), item.selected}});
    }
    return list;
}

QVariantMap Backend::selectionInfo() const
{
    for (const Item &item : m_document.items) {
        if (!item.selected)
            continue;
        QVariantMap info = item.toJson(true).toVariantMap();
        info[QStringLiteral("label")] = item.label();
        info[QStringLiteral("size")] = item.kind == Kind::Text || item.kind == Kind::Formula
                                           ? item.fontSize : item.size;
        info[QStringLiteral("strokeName")] = item.stroke.name(QColor::HexRgb);
        info[QStringLiteral("fillName")] = item.isFilled() ? item.fill.name(QColor::HexArgb)
                                                           : QStringLiteral("none");
        info[QStringLiteral("hasFill")] = item.isFilled();
        info[QStringLiteral("count")] = m_document.selection.size();
        return info;
    }
    return QVariantMap{{QStringLiteral("count"), 0}};
}

QVariantList Backend::searchComponents(const QString &query) const
{
    QVariantList result;
    const QMap<QString, QStringList> groups = componentGroups();
    const QString needle = query.trimmed();
    Q_UNUSED(groups)
    for (const QString &name : sessionSymbolNames()) {
        if (needle.isEmpty() || name.contains(needle, Qt::CaseInsensitive)
            || QStringLiteral("常用").contains(needle))
            result.append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("group"), QStringLiteral("常用")}});
    }
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        for (const QString &name : it.value()) {
            if (!needle.isEmpty()
                && !name.contains(needle, Qt::CaseInsensitive)
                && !it.key().contains(needle, Qt::CaseInsensitive))
                continue;
            result.append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("group"), it.key()}});
        }
    }
    return result;
}

QStringList Backend::commonComponents() const
{
    // 「常用」页按设计稿固定八项，顺序即环上 1..8
    return {QStringLiteral("三棱镜"), QStringLiteral("凸透镜"), QStringLiteral("平面镜"),
            QStringLiteral("单摆"), QStringLiteral("坐标轴"), QStringLiteral("正弦曲线"),
            QStringLiteral("苯环"), QStringLiteral("球棍模型")};
}

QStringList Backend::subjectOrder() const
{
    // 学科栏固定顺序（规范 §6 的四个学科在前，其余按数据分类补齐）
    const QStringList preferred{QStringLiteral("物理"), QStringLiteral("数学"), QStringLiteral("化学"),
                                QStringLiteral("平面几何"), QStringLiteral("立体几何"),
                                QStringLiteral("电路"), QStringLiteral("信号与电路"),
                                QStringLiteral("工程力学"), QStringLiteral("连接与箭头"),
                                QStringLiteral("流程与标注"), QStringLiteral("通用")};
    const QMap<QString, QStringList> groups = componentGroups();
    QStringList result;
    for (const QString &name : preferred)
        if (groups.contains(name))
            result.append(name);
    for (auto it = groups.begin(); it != groups.end(); ++it)
        if (!result.contains(it.key()))
            result.append(it.key());
    return result;
}

namespace {

QString number(double value)
{
    return QString::number(value, 'f', 2);
}

QString pathToString(const QPainterPath &path, const QPointF &offset, const QPointF &scale)
{
    QString d;
    const auto map = [&](const QPainterPath::Element &element) {
        return QPointF((element.x + offset.x()) * scale.x(), (element.y + offset.y()) * scale.y());
    };
    for (int i = 0; i < path.elementCount(); ++i) {
        const QPainterPath::Element element = path.elementAt(i);
        const QPointF point = map(element);
        switch (element.type) {
        case QPainterPath::MoveToElement:
            d += QStringLiteral("M%1 %2 ").arg(number(point.x()), number(point.y()));
            break;
        case QPainterPath::LineToElement:
            d += QStringLiteral("L%1 %2 ").arg(number(point.x()), number(point.y()));
            break;
        case QPainterPath::CurveToElement: {
            if (i + 2 >= path.elementCount())
                break;
            const QPointF c2 = map(path.elementAt(i + 1));
            const QPointF end = map(path.elementAt(i + 2));
            d += QStringLiteral("C%1 %2 %3 %4 %5 %6 ")
                     .arg(number(point.x()), number(point.y()), number(c2.x()), number(c2.y()),
                          number(end.x()), number(end.y()));
            i += 2;
            break;
        }
        default:
            break;
        }
    }
    return d;
}

} // namespace

QVariantMap Backend::componentPreview(const QString &name) const
{
    // 元件环里画的是元件实体轮廓，不是占位图标
    if (isSessionSymbol(name)) {
        const QJsonObject entry = sessionSymbols().value(name).toObject();
        QString d;
        for (const QJsonValue &value : entry.value(QStringLiteral("parts")).toArray()) {
            const QString part = value.toObject().value(QStringLiteral("d")).toString();
            if (!part.isEmpty())
                d += part + QLatin1Char(' ');
        }
        return QVariantMap{{QStringLiteral("d"), d},
                           {QStringLiteral("w"), entry.value(QStringLiteral("w")).toDouble(60)},
                           {QStringLiteral("h"), entry.value(QStringLiteral("h")).toDouble(55)}};
    }

    if (!masters().contains(name))
        return QVariantMap{};

    QPainterPath outline;
    QPainterPath ink;
    const QJsonArray parts = masters().value(name).toObject().value(QStringLiteral("parts")).toArray();
    readMasters(parts, 1.0, outline, ink);
    QPainterPath merged = outline;
    merged.addPath(ink);
    const QRectF box = merged.boundingRect();
    if (box.isEmpty() || box.width() <= 0 || box.height() <= 0)
        return QVariantMap{{QStringLiteral("d"), QString()},
                           {QStringLiteral("w"), 60}, {QStringLiteral("h"), 55}};

    // 归一化到原点，长边缩放到 60，保证所有母版在同一视觉尺度
    const double scale = 60.0 / qMax(box.width(), box.height());
    return QVariantMap{{QStringLiteral("d"), pathToString(merged, -box.topLeft(), QPointF(scale, scale))},
                       {QStringLiteral("w"), box.width() * scale},
                       {QStringLiteral("h"), box.height() * scale}};
}

QVariantMap Backend::componentCatalog() const
{
    QVariantMap catalog;
    const QMap<QString, QStringList> groups = componentGroups();
    for (auto it = groups.begin(); it != groups.end(); ++it)
        catalog.insert(it.key(), it.value());
    return catalog;
}

void Backend::undo()
{
    command(QVariantMap{{QStringLiteral("op"), QStringLiteral("undo")}});
}

void Backend::redo()
{
    command(QVariantMap{{QStringLiteral("op"), QStringLiteral("redo")}});
}

bool Backend::saveTo(const QString &path)
{
    const QJsonDocument document(m_document.toJson(false));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(document.toJson(QJsonDocument::Indented)) > 0;
}

bool Backend::openFrom(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return false;
    m_document.fromJson(document.object());
    m_document.resetHistory();
    emit changed();
    return true;
}

bool Backend::exportTo(const QString &path, const QString &scope, int dpi, bool transparentBackground)
{
    QRectF bounds = m_document.board;
    if (scope == QLatin1String("selection")) {
        bounds = m_document.selectionBounds();
        if (bounds.isNull())
            return false;
    } else if (scope == QLatin1String("content")) {
        bounds = QRectF();
        for (const Item &item : m_document.items) {
            const QRectF itemBounds = item.selectionBounds();
            bounds = bounds.isNull() ? itemBounds : bounds.united(itemBounds);
        }
        if (bounds.isNull())
            return false;
        bounds = bounds.adjusted(-8, -8, 8, 8);
    }

    const QFileInfo info(path);
    info.dir().mkpath(QStringLiteral("."));
    const QString suffix = info.suffix().toLower();

    QPainter painter;
    if (suffix == QLatin1String("svg")) {
        QSvgGenerator generator;
        generator.setFileName(path);
        generator.setSize(bounds.size().toSize());
        generator.setViewBox(QRect(QPoint(0, 0), bounds.size().toSize()));
        generator.setResolution(96);
        generator.setTitle(m_documentName);
        if (!painter.begin(&generator))
            return false;
        painter.fillRect(QRectF(QPointF(0, 0), bounds.size()), Qt::white);
        painter.translate(-bounds.topLeft());
        m_document.paint(&painter, false);
        painter.end();
        return true;
    }

    if (suffix == QLatin1String("pdf")) {
        QPdfWriter writer(path);
        writer.setResolution(96);
        writer.setPageSize(QPageSize(bounds.size() * 72.0 / 96.0, QPageSize::Point));
        writer.setPageMargins(QMarginsF());
        if (!painter.begin(&writer))
            return false;
        painter.fillRect(QRectF(QPointF(0, 0), bounds.size()), Qt::white);
        painter.scale(96.0 / 72.0, 96.0 / 72.0);
        painter.translate(-bounds.topLeft());
        m_document.paint(&painter, false);
        painter.end();
        return true;
    }

    const double scale = dpi / 96.0;
    QImage image((bounds.size() * scale).toSize(), QImage::Format_ARGB32_Premultiplied);
    image.setDotsPerMeterX(qRound(dpi / 0.0254));
    image.setDotsPerMeterY(qRound(dpi / 0.0254));
    image.fill(transparentBackground ? Qt::transparent : Qt::white);
    if (!painter.begin(&image))
        return false;
    painter.scale(scale, scale);
    painter.translate(-bounds.topLeft());
    m_document.paint(&painter, false);
    painter.end();
    return image.save(path, suffix == QLatin1String("jpg") ? "JPG" : "PNG");
}

void Backend::seedDemo()
{
    m_document = Document();

    Item title;
    title.kind = Kind::Text;
    title.text = QStringLiteral("Dispersion of light");
    title.pos = QPointF(42, 60);
    title.fontKey = QStringLiteral("serif");
    title.fontSize = 54;
    title.stroke = QColor(QStringLiteral("#233454"));
    m_document.add(title);

    Item prism;
    prism.kind = Kind::Symbol;
    prism.symbol = QStringLiteral("三棱镜");
    prism.pos = QPointF(335, 150);
    prism.size = 4.5;
    prism.stroke = QColor(QStringLiteral("#344763"));
    prism.width = 1.7;
    prism.fill = QColor(QStringLiteral("#D6EBF4"));
    m_document.add(prism);

    for (int i = 0; i < 6; ++i) {
        Item beam;
        beam.kind = Kind::Arrow;
        beam.points = QPolygonF{QPointF(0, 0), QPointF(300, 27.0 + i * 22.0)};
        beam.pos = QPointF(502, 269);
        beam.stroke = QColor(QStringList{QStringLiteral("#8250CE"), QStringLiteral("#2696E3"),
                                        QStringLiteral("#23BE8A"), QStringLiteral("#F4CC22"),
                                        QStringLiteral("#FF8F25"), QStringLiteral("#F24454")}.at(i));
        beam.width = 6;
        m_document.add(beam);
    }
    m_document.clearSelection();
    m_document.resetHistory();
    setHint(QStringLiteral("已载入棱镜色散示例"));
    emit changed();
}

} // namespace trace
