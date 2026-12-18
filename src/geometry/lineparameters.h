#pragma once
#include "core/item.h"

namespace trace {
// Both the inspector and update commands use absolute scene coordinates.
inline bool editableLine(Item &item, QLineF &line)
{
    if (!item.isLinework() || !item.clip.isEmpty() || !item.startId.isEmpty() ||
        !item.endId.isEmpty() || !item.ensureEdges() || item.edges.size()!=1 ||
        item.edges.first().curved || !item.localToScene().isInvertible()) return false;
    const auto &edge=item.edges.first();
    line=item.localToScene().map(QLineF(item.nodes.at(edge.from),item.nodes.at(edge.to)));
    return !line.isNull() && qIsFinite(line.length());
}
}
