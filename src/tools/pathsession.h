#pragma once
#include <QPolygonF>
#include <optional>
#include <QHash>
#include <QUuid>
#include "core/item.h"

namespace trace {
struct PathSession {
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
