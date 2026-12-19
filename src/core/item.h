#pragma once

#include <QColor>
#include <QLineF>
#include <QFont>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainterPath>
#include <QPointF>
#include <QPolygonF>
#include <QString>
#include <QStringList>
#include <QTransform>
#include <QVector>

namespace trace {

enum class Kind {
    Path,      // 折线路径
    Curve,     // 单段或多段曲线路径
    Rect,
    Ellipse,
    Arrow,
    Text,
    Formula,   // LaTeX 公式（MathJax 后台渲染）
    Symbol     // 104 个教材母版之一
};

QString kindName(Kind kind);
Kind kindFromName(const QString &name);

enum class CurveForm { Cubic, Quadratic, Arc, Spline };

struct Edge {
    int from = 0;
    int to = 0;
    bool curved = false;
    QPointF c1, c2;
    QJsonObject style;
    CurveForm form = CurveForm::Cubic;
};

struct Item {
    QString id;
    Kind kind = Kind::Path;
    QPointF pos;
    QTransform linear;
    QString shape;
    int sides = 0;
    bool geometryEdited = false;
    static constexpr int maxPolygonSides = 256;
    static QStringList mathShapes();
    static Item mathShape(const QString &name, int sides = 5);
    bool setPolygonSides(int count);
    bool preservesProportions() const;
    bool isCircle() const;
    double lineHitRadius(double unitsPerPixel) const { return width/2 + 15*unitsPerPixel; }
    bool isLinework() const {
        return kind==Kind::Arrow || kind==Kind::Curve || (kind==Kind::Path && shape.isEmpty());
    }
    void transformInScene(const QTransform &transform);
    double rotationDegrees() const;
    void setRotationDegrees(double degrees);
    QPointF geometryCenter() const;
    QVector<QPointF> geometryHandles() const;

    // 基本图元
    double w = 0;
    double h = 0;
    QPolygonF points;     // 局部坐标：折线顶点 / 箭头两端点
    QPointF ctrl;         // 曲线控制点（局部坐标）

    // 元件
    QString symbol;
    double size = 1.0;

    // 文字与公式
    QString text;
    QString fontKey = QStringLiteral("sans");
    double fontSize = 20;
    bool italic = false;
    double lineHeight = 1;
    QString textAlign = "left";
    double cornerRadius = 0;
    bool transparentFill = false;
    bool hasFill() const { return transparentFill || isFilled(); }
    bool canRound() const {
        if (kind!=Kind::Rect || !clip.isEmpty() || geometryEdited || !nodeModes.isEmpty()) return false;
        for (const auto &edge:edges) if (!edge.style.isEmpty()) return false;
        return true;
    }
    bool bold = false;
    double objectOpacity = 1;
    double spacing = 0;

    // 外观
    QColor stroke = QColor(QStringLiteral("#233454"));
    QColor fill = Qt::transparent;
    double width = 1.7;
    bool flipX = false;
    QJsonObject lineStyle;
    QJsonObject nodeModes;
    QVector<QPointF> nodes;
    QVector<Edge> edges;
    bool ensureEdges();
    void setOutlineField(const QString &key, const QJsonValue &value);
    static QPainterPath circularArc(QPointF start, QPointF through, QPointF end);
    QPainterPath edgePath(const Edge &edge) const;
    static QPainterPath markerPath(const QPainterPath &path, bool start, const QJsonObject &style);
    QTransform localToScene() const;


    // 结构
    QString group;
    QString name;
    bool hidden = false;
    bool locked = false;
    QVector<QLineF> cutBorders; // Local segments, clipped by the current fragment mask.
    QVector<QPointF> clip;   // 切割后的多边形裁剪域（局部坐标）
    int z = 0;

    // 参数化母版（圆柱 height/cap、环形微元 opening、函数曲线 expression）
    double cap = 12;
    double height = 100;
    double opening = 32;
    QString expression = QStringLiteral("sin(x)");
    double xmin = -5;
    double xmax = 5;

    // 关联几何（引线挂接、交点、垂线）
    QString startId;
    QString endId;
    QPointF startAnchor{0.5, 0.5};
    QPointF endAnchor{0.5, 0.5};

    bool selected = false;

    bool isSessionSymbol() const;
    QSizeF sessionSymbolSize() const;
    QPainterPath localPath() const;
    QPainterPath localInk() const;
    QPainterPath scenePath() const;
    QRectF localBounds() const;
    QRectF sceneBounds() const;
    QRectF selectionBounds() const;
    QRectF fragmentDimensions() const;
    QString label() const;
    QFont resolvedFont() const;
    bool isFilled() const { return fill.alpha() > 0; }

    QJsonObject toJson(bool withSelection = false) const;
    static Item fromJson(const QJsonObject &object);
};

} // namespace trace
