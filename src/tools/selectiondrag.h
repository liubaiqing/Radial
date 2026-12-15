#pragma once
#include "core/document.h"

namespace trace {
struct SelectionDrag {
    const QVector<Item> &originals;
    QRectF box;
    QPointF transformCenter;
    int geometryHandle, rx, ry;
    bool locked;
    bool transforming() const { return geometryHandle>=0 || rx || ry; }
    void apply(Document &document, QPointF delta, bool fromCenter, bool proportional) const;
};
}
