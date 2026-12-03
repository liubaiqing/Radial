#pragma once

#include <QPointF>
#include <QQuickPaintedItem>
#include <QVariantMap>

namespace trace {

class Backend;

// 画板：屏幕与导出共用同一份 Document::paint
class BoardItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(trace::Backend *backend READ backend WRITE setBackend NOTIFY backendChanged)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(QString pendingSymbol READ pendingSymbol WRITE setPendingSymbol NOTIFY pendingSymbolChanged)
    Q_PROPERTY(bool snapEnabled READ snapEnabled WRITE setSnapEnabled NOTIFY snapEnabledChanged)

public:
    explicit BoardItem(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    Backend *backend() const { return m_backend; }
    void setBackend(Backend *backend);
    QString tool() const { return m_tool; }
    void setTool(const QString &tool);
    QString pendingSymbol() const { return m_pendingSymbol; }
    void setPendingSymbol(const QString &symbol);
    bool snapEnabled() const { return m_snap; }
    void setSnapEnabled(bool enabled);

    Q_INVOKABLE QPointF toScene(const QPointF &local) const;
    Q_INVOKABLE void cancelPending();
    Q_INVOKABLE void finishPendingPath();

signals:
    void backendChanged();
    void toolChanged();
    void textRequested(const QPointF &scenePoint);
    void placementRequested(const QPointF &scenePoint);
    void interactionFinished();
    void pendingSymbolChanged();
    void snapEnabledChanged();
    void pendingPathChanged(int count);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;

private:
    QPointF snap(const QPointF &point) const;
    void finishShape(const QPointF &start, const QPointF &end);

    Backend *m_backend = nullptr;
    QString m_tool = QStringLiteral("select");
    QString m_pendingSymbol;
    bool m_snap = false;
    QPointF m_press;
    QPointF m_cursor;
    bool m_dragging = false;
    bool m_moved = false;
    bool m_dragSnapshotTaken = false;
    QVector<QPointF> m_pending;   // 折线 / 曲线已落点

public:
    QPointF pendingStart() const { return m_pending.isEmpty() ? QPointF() : m_pending.first(); }
    const QVector<QPointF> &pending() const { return m_pending; }
    QPointF dragStart() const { return m_press; }
    QPointF dragCursor() const { return m_cursor; }
    bool dragging() const { return m_dragging; }
};

} // namespace trace
