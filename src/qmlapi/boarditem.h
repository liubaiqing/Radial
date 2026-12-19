#pragma once

#include "core/document.h"
#include "tools/precision.h"
#include <QPointF>
#include <QQuickPaintedItem>
#include <QVariantMap>
#include <optional>
#include "rendering/toolcursor.h"

class QSinglePointEvent;

namespace trace {

class Backend;

// 画板：屏幕与导出共用同一份 Document::paint
class BoardItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QString pointerAction READ pointerAction NOTIFY pointerActionChanged)
    Q_PROPERTY(QVariantList measurements READ measurements NOTIFY measurementsChanged)
    Q_PROPERTY(QVariantMap overlayColors READ overlayColors WRITE setOverlayColors)
    Q_PROPERTY(QPointF viewOrigin READ viewOrigin WRITE setViewOrigin NOTIFY viewChanged)
    Q_PROPERTY(qreal viewScale READ viewScale WRITE setViewScale NOTIFY viewChanged)
    Q_PROPERTY(bool exportPreview READ exportPreview WRITE setExportPreview)
    Q_PROPERTY(bool fineTune READ fineTune WRITE setFineTune NOTIFY fineTuneChanged)
    Q_PROPERTY(int polygonSides MEMBER m_polygonSides)
    Q_PROPERTY(bool locked MEMBER m_locked NOTIFY lockedChanged)
    Q_PROPERTY(bool dragging READ dragging NOTIFY draggingChanged)
    Q_PROPERTY(trace::Backend *backend READ backend WRITE setBackend NOTIFY backendChanged)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(QString pendingSymbol READ pendingSymbol WRITE setPendingSymbol NOTIFY pendingSymbolChanged)
    Q_PROPERTY(QVariantMap cursorOptions MEMBER m_cursorOptions NOTIFY cursorOptionsChanged)
    Q_PROPERTY(bool smartGuides MEMBER m_guides)
    Q_PROPERTY(bool snapPoints MEMBER m_points)
    Q_PROPERTY(bool snapGrid MEMBER m_grid)
    Q_PROPERTY(bool snapPixels MEMBER m_pixels)
    Q_PROPERTY(int snapTolerance MEMBER m_tolerance)
    Q_PROPERTY(int gridStep MEMBER m_gridStep NOTIFY gridDisplayChanged)
    Q_PROPERTY(bool showGrid MEMBER m_showGrid NOTIFY gridDisplayChanged)
    Q_PROPERTY(bool snapEnabled READ snapEnabled WRITE setSnapEnabled NOTIFY snapEnabledChanged)

public:
    QVariantMap overlayColors() const { return m_overlayColors; }
    void setOverlayColors(const QVariantMap &colors) { m_overlayColors=colors; update(); }
    explicit BoardItem(QQuickItem *parent = nullptr);

    Q_INVOKABLE void previewLocal(const QString &name,QPointF point);
    Q_INVOKABLE QString previewBoolean(const QString &mode);
    Q_INVOKABLE bool previewArray(const QVariantMap &request);
    void paint(QPainter *painter) override;
    bool contains(const QPointF &point) const override;
    QPointF viewOrigin() const { return m_viewOrigin; }
    qreal viewScale() const { return m_viewScale; }
    bool exportPreview() const { return m_exportPreview; }
    void setExportPreview(bool enabled) { m_exportPreview=enabled; update(); }
    bool fineTune() const { return m_fineTune; }
    void setFineTune(bool value);
    void setViewOrigin(QPointF origin);
    void setViewScale(qreal scale);

    Backend *backend() const { return m_backend; }
    void setBackend(Backend *backend);
    QString tool() const { return m_tool; }
    void setTool(const QString &tool);
    QString pendingSymbol() const { return m_pendingSymbol; }
    void setPendingSymbol(const QString &symbol);
    bool snapEnabled() const { return m_snap; }
    void setSnapEnabled(bool enabled);

    Q_INVOKABLE QPointF toScene(const QPointF &local) const;
    Q_SIGNAL void resumeTool(QString toolName);
    Q_INVOKABLE void suspendPath();
    Q_INVOKABLE void restorePath();
    Q_INVOKABLE void cancelPending();
    Q_INVOKABLE void finishPendingPath();
    Q_INVOKABLE void setEndpointShift(bool held);
    Q_PROPERTY(bool endpointDrag READ endpointDrag NOTIFY draggingChanged)
    bool endpointDrag() const { return m_localDrag && m_endpointPivot.has_value(); }

public:
    QString pointerAction() const;
    QVariantList measurements() const;
    Q_INVOKABLE bool precisionKey(int key,bool backwards);
signals:
    void pointerActionChanged();
    void measurementsChanged();
    void gridDisplayChanged();
    void cursorOptionsChanged();
    void viewChanged();
    void lockedChanged();
    void draggingChanged();
    void backendChanged();
    void toolChanged();
    void geometryPressed();
    void objectMenuRequested(const QPointF &localPoint, bool blank);
    void textRequested(const QPointF &scenePoint);
    void drawingFinished();
    void interactionFinished();
    void pendingSymbolChanged();
    void snapEnabledChanged();
    void fineTuneChanged();
    void pendingPathChanged(int count);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;

private:
    QString m_localName;
    QPointF m_localPoint;
    std::optional<Document> m_localSample;
    QVector<QRectF> m_localBounds;
    std::optional<Document> m_booleanPreview;
    QVector<QTransform> m_arrayTransforms;
    QPointF snap(QPointF point, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    void paintGuides(QPainter *painter) const;
    bool m_showGrid=false;
    bool m_guides=true, m_points=true, m_grid=false, m_pixels=false;
    int m_tolerance=6, m_gridStep=8;
    bool m_targetsReady=false;
    QVector<QRectF> m_targets;
    enum class SnapKind { End, Center, Middle, Intersection, Tangent };
    struct SnapPoint { QPointF position; SnapKind kind; };
    QVector<SnapPoint> m_anchors;
    QVector<QLineF> m_segments;
    QVector<QTransform> m_unitCircles;
    QRectF m_moveBounds;
    QVector<QLineF> m_guideLines;
    QStringList m_guideLabels;
    QPointF m_guidePosition;
    double unitsPerPixel() const;
    void beginPointDrag(const Item &item, QPointF pivot, QPointF click);
    void commitPendingPath();
    void updatePointDrag(QPointF scenePoint, bool shift);
    std::optional<QPointF> m_endpointPivot;
    QPointF m_pointPointer;
    void finishPointDrag(bool commit);
    Item componentAt(QPointF position) const;
    bool pathTool() const;
    bool drawingTool() const;
    std::optional<Item> pathItem(const QPolygonF &points) const;
    std::optional<Item> dragItem(QPointF end) const;
    struct HandleHit {
        int x=0,y=0,rod=-1;
        QRectF box;
        QPointF center;
        QString piece;
        explicit operator bool() const { return x || y || rod>=0; }
    };
    struct PartHit {
        QString id;
        QPointF position;
        int node=-1, edge=-1, tangent=0;
        QPointF direction;
    };
    HandleHit transformAt(QPointF point) const;
    PartHit partAt(QPointF point,Qt::KeyboardModifiers mods,bool endpointsOnly) const;
    const Item *pointerTarget(QPointF point,bool &blocked) const;
    void refreshCursor();
    void trackCursor(const QSinglePointEvent *event);
    Precision m_input;
    Precision metrics() const;
    void finishGesture(QPointF end,Qt::KeyboardModifiers mods,bool inside);
    QVariantMap m_cursorOptions;
    std::optional<ToolCursor> m_lastCursor;
    QPointF m_pointer;
    Qt::KeyboardModifiers m_mods{};
    std::optional<SnapPoint> m_snapHit;
    void paintSnapMarker(QPainter *painter) const;
    void applySelectionDrag(Qt::KeyboardModifiers modifiers);

    // Keep geometry bounds across camera changes. The view transform does not
    // change them and should never walk the geometry to rebuild them.
    QVector<QRectF> m_renderBounds;
    QPointF m_viewOrigin;
    qreal m_viewScale=1;
    Backend *m_backend = nullptr;
    QString m_tool = QStringLiteral("select");
    QVariantMap m_overlayColors;
    QColor overlay(const QString &role) const { return m_overlayColors.value(role).value<QColor>(); }
    QString m_pendingSymbol;
    int m_polygonSides=5;
    std::optional<QPointF> m_lastPlacement;
    bool m_exportPreview=false;
    bool m_snap = false;
    bool m_fineTune = false;
    bool m_locked = false;
    bool m_localDrag = false;
    int m_curveHandle = 0;
    int m_handleEdge = -1;
    Item m_pointDragOriginal;
    QPointF m_pointDragOrigin, m_pointDragClick, m_pointDragLast;
    bool m_pointDragChanged = false;
    QPointF m_press;
    std::optional<QPointF> m_rightPress;
    QPointF m_cursor;
    bool m_dragging = false;
    bool m_marquee = false;
    bool m_extendSelection = false;
    QPointF m_rawPress;
    void selectToolTarget();
    void selectArea(QPointF end);
    int m_rx = 0, m_ry = 0;
    int m_geometryHandle = -1;
    QPointF m_transformCenter;
    QRectF m_box;
    QVector<Item> m_original;
    bool m_moved = false;
    bool m_pointerOnBoard = false;
    bool m_dragSnapshotTaken = false;
    QPolygonF m_handles;
    QVector<QPointF> m_pending;   // 折线 / 曲线已落点

public:
    QPointF pendingStart() const { return m_pending.isEmpty() ? QPointF() : m_pending.first(); }
    const QVector<QPointF> &pending() const { return m_pending; }
    QPointF dragStart() const { return m_press; }
    QPointF dragCursor() const { return m_cursor; }
    bool dragging() const { return m_dragging || m_localDrag; }
};

} // namespace trace
