#pragma once
#include <QCursor>
#include <QColor>

namespace trace {
struct ToolCursor {
    enum Shape { Pointer, Text, Scissors, Stretch, Move, Node, Edge, Tangent, Rod, Grab, Grabbing };
    enum Badge { None, Add, Remove, Snap, Constraint, Forbidden };
    Shape shape=Pointer;
    Badge badge=None;
    bool fine=false, hot=false, active=false, contrast=false;
    int size=28, angle=0;
    double dpr=1;
    QColor accent{"#6945DD"};
    bool operator==(const ToolCursor &) const = default;
    QCursor render() const;
};
}
