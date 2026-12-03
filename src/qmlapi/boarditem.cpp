#include "qmlapi/boarditem.h"

#include <QDebug>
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
    if (m_backend)
        connect(m_backend, &Backend::changed, this, [this] { update(); });
    connect(&FormulaService::instance(), &FormulaService::rendered, this, [this] { update(); });
    emit backendChanged();
    update();
}

void BoardItem::setTool(const QString &tool)
{
    if (m_tool == tool)
        return;
    m_tool = tool;
    m_pending.clear();
    emit toolChanged();
    update();
}

void BoardItem::setPendingSymbol(const QString &symbol)
{
    if (m_pendingSymbol == symbol)
        return;
    m_pendingSymbol = symbol;
    emit pendingSymbolChanged();
    update();
}

void BoardItem::cancelPending()
{
    m_pending.clear();
    m_dragging = false;
    m_moved = false;
    emit pendingPathChanged(0);
    update();
}

void BoardItem::finishPendingPath()
{
    if (!m_backend || m_pending.size() < 2) {
        cancelPending();
        return;
    }
    const QPointF origin = m_pending.first();
    if (m_tool == QLatin1String("curve") && m_pending.size() >= 3) {
        const QPointF control = m_pending.at(1) - origin;
        const QPointF end = m_pending.at(2) - origin;
        m_backend->command(QVariantMap{{QStringLiteral("op"), QStringLiteral("add")},
                                       {QStringLiteral("type"), QStringLiteral("curve")},
                                       {QStringLiteral("x"), origin.x()},
                                       {QStringLiteral("y"), origin.y()},
                                       {QStringLiteral("quad"), QVariantList{control.x(), control.y()}},
                                       {QStringLiteral("points"), QVariantList{QVariantList{end.x(), end.y()}}}});
    } else {
        QVariantList points;
        for (const QPointF &point : m_pending)
            points.append(QVariantList{point.x() - origin.x(), point.y() - origin.y()});
        m_backend->command(QVariantMap{{QStringLiteral("op"), QStringLiteral("add")},
                                       {QStringLiteral("type"), QStringLiteral("path")},
                                       {QStringLiteral("x"), origin.x()},
                                       {QStringLiteral("y"), origin.y()},
                                       {QStringLiteral("points"), points}});
    }
    cancelPending();
    emit interactionFinished();
}

QPointF BoardItem::toScene(const QPointF &local) const
{
    if (width() <= 0 || height() <= 0 || !m_backend)
        return local;
    const QRectF board = m_backend->document().board;
    return QPointF(local.x() * board.width() / width(), local.y() * board.height() / height());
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

void BoardItem::paint(QPainter *painter)
{
    if (!m_backend) {
        qWarning("BoardItem::paint 无 backend");
        return;
    }

    const Document &document = m_backend->document();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QRectF board = document.board;
    painter->save();
    painter->scale(width() / board.width(), height() / board.height());
    painter->setClipRect(board);
    document.paint(painter, true);

    // 拖动预览
    if (m_dragging && m_moved) {
        QPen pen(QColor(QStringLiteral("#8A68CD")), 1.5);
        pen.setDashPattern({4, 3});
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        if (m_tool == QLatin1String("rect") || m_tool == QLatin1String("ellipse")) {
            painter->drawRect(QRectF(m_press, m_cursor).normalized());
        } else if (m_tool == QLatin1String("arrow")) {
            painter->drawLine(m_press, m_cursor);
        } else if (m_tool == QLatin1String("cut")) {
            QPen cutPen(QColor(QStringLiteral("#CE425D")), 2);
            painter->setPen(cutPen);
            painter->drawLine(m_press, m_cursor);
        }
    }

    // 画板辅助线（不进入导出）
    for (const QJsonValue &value : document.artboards) {
        const QJsonObject artboard = value.toObject();
        const QJsonArray rect = artboard.value(QStringLiteral("rect")).toArray();
        if (rect.size() != 4)
            continue;
        QPen pen(QColor(QStringLiteral("#A6B7B8")), 1, Qt::DashLine);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        const QRectF box(rect.at(0).toDouble(), rect.at(1).toDouble(),
                         rect.at(2).toDouble(), rect.at(3).toDouble());
        painter->drawRect(box);
        painter->setPen(QPen(QColor(QStringLiteral("#6A6080"))));
        painter->drawText(box.topLeft() - QPointF(0, 4), artboard.value(QStringLiteral("name")).toString());
    }

    // 元件放置的半透明预览
    if (m_tool == QLatin1String("place") && !m_pendingSymbol.isEmpty()) {
        Item ghost;
        ghost.kind = Kind::Symbol;
        ghost.symbol = m_pendingSymbol;
        ghost.pos = m_cursor;
        ghost.size = 1.6;
        ghost.stroke = QColor(QStringLiteral("#344763"));
        ghost.width = 1.4;
        painter->save();
        painter->setOpacity(0.5);
        document.paintItem(painter, ghost);
        painter->restore();
    }

    // 折线 / 曲线已落点
    if (!m_pending.isEmpty()) {
        QPen pen(QColor(QStringLiteral("#8A68CD")), 2);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawPolyline(QPolygonF(m_pending));
        for (const QPointF &point : m_pending)
            painter->drawEllipse(point, 3, 3);
    }
    painter->restore();
}

void BoardItem::mousePressEvent(QMouseEvent *event)
{
    if (!m_backend || event->button() != Qt::LeftButton) {
        QQuickPaintedItem::mousePressEvent(event);
        return;
    }
    m_press = snap(toScene(event->position()));
    m_cursor = m_press;
    m_moved = false;

    Document &document = m_backend->document();

    if (m_tool == QLatin1String("select")) {
        const QVector<QString> hits = document.hitTestAll(m_press, 4);
        if (event->modifiers() & Qt::ShiftModifier) {
            if (!document.selection.contains(hits.value(0))) {
                if (!hits.isEmpty())
                    document.toggleSelection(hits.value(0));
            } else {
                document.toggleSelection(hits.value(0));
            }
        } else if (!hits.isEmpty()) {
            if (!document.selection.contains(hits.value(0)))
                document.setSelection({hits.first()});
            m_dragging = true;
        } else {
            document.clearSelection();
        }
        m_backend->touch();
        event->accept();
        return;
    }

    if (m_tool == QLatin1String("pen") || m_tool == QLatin1String("curve")) {
        m_pending.append(m_press);
        emit pendingPathChanged(m_pending.size());
        if (m_tool == QLatin1String("curve") && m_pending.size() >= 3)
            finishPendingPath();
        update();
        event->accept();
        return;
    }

    if (m_tool == QLatin1String("place")) {
        emit placementRequested(m_press);
        event->accept();
        return;
    }

    if (m_tool == QLatin1String("text") || m_tool == QLatin1String("formula")) {
        emit textRequested(m_press);
        event->accept();
        return;
    }

    m_dragging = true;
    event->accept();
}

void BoardItem::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_backend) {
        QQuickPaintedItem::mouseMoveEvent(event);
        return;
    }
    m_cursor = snap(toScene(event->position()));
    if (!m_dragging) {
        update();
        return;
    }
    Q_UNUSED(event)
    if (!m_moved && QLineF(m_press, m_cursor).length() > 2)
        m_moved = true;

    if (m_tool == QLatin1String("select") && m_moved) {
        Document &document = m_backend->document();
        m_dragSnapshotTaken = true;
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
    if (!m_backend) {
        QQuickPaintedItem::mouseReleaseEvent(event);
        return;
    }
    const QPointF end = snap(toScene(event->position()));
    const bool wasDragging = m_dragging;
    m_dragging = false;
    if (m_dragSnapshotTaken && m_backend) {
        m_backend->document().pushState();
        m_dragSnapshotTaken = false;
    }

    if (m_tool == QLatin1String("select") || m_tool == QLatin1String("pen") || m_tool == QLatin1String("curve")) {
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

    if (m_tool == QLatin1String("rect") || m_tool == QLatin1String("ellipse")) {
        const QRectF box = QRectF(m_press, end).normalized();
        if (box.width() > 3 && box.height() > 3) {
            QVariantMap request{{QStringLiteral("op"), QStringLiteral("add")},
                                {QStringLiteral("type"), m_tool},
                                {QStringLiteral("x"), box.left()},
                                {QStringLiteral("y"), box.top()},
                                {QStringLiteral("w"), box.width()},
                                {QStringLiteral("h"), box.height()}};
            m_backend->command(request);
        }
    } else if (m_tool == QLatin1String("arrow")) {
        if (QLineF(m_press, end).length() > 4) {
            m_backend->command(QVariantMap{{QStringLiteral("op"), QStringLiteral("add")},
                                           {QStringLiteral("type"), QStringLiteral("arrow")},
                                           {QStringLiteral("x"), m_press.x()},
                                           {QStringLiteral("y"), m_press.y()},
                                           {QStringLiteral("points"), QVariantList{QVariantList{0, 0},
                                                                                  QVariantList{end.x() - m_press.x(),
                                                                                               end.y() - m_press.y()}}}});
        }
    }
    m_moved = false;
    m_press = end;
    update();
    emit interactionFinished();
    event->accept();
}

void BoardItem::mouseDoubleClickEvent(QMouseEvent *event)
{
    Q_UNUSED(event)
    if (!m_backend)
        return;
    m_backend->setHint(QStringLiteral("双击进入参数编辑（属性面板尚未接入）"));
}

void BoardItem::hoverMoveEvent(QHoverEvent *event)
{
    m_cursor = toScene(event->position());
    update();
    QQuickPaintedItem::hoverMoveEvent(event);
}

} // namespace trace
