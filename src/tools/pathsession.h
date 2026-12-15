#pragma once
#include <QPolygonF>
#include <optional>
#include <QHash>
#include <QUuid>
#include "core/item.h"

namespace trace {
namespace DrawingTools {
void applyDefaultStyle(Item &item);
std::optional<Item> curveItem(const QString &tool,const QPolygonF &points,const QPolygonF &handles);
Item component(const QString &symbol,int sides,QPointF position);
std::optional<Item> drag(const QString &tool,QPointF press,QPointF end,double pixel);
}
struct PathSession {
    QPolygonF through(QPointF press,QPointF end,bool dragging,double pixel) const;
    QString tool;
    QPolygonF anchors, handles;
    std::optional<Item> geometry() const;
    QString description(int board) const {
        static const QHash<QString,QString> labels={{"pen","折线"},{"curve","二次贝塞尔曲线"},
            {"cubic","三次贝塞尔曲线"},{"spline","过点样条"},{"arc","三点圆弧"}};
        return QStringLiteral("画板 %1    %2    %3 个锚点").arg(board+1).arg(labels.value(tool,tool)).arg(anchors.size());
    }
};
using ToolSessions=QHash<QUuid,PathSession>;
} // namespace trace
