#pragma once
#include "core/document.h"
namespace trace { bool arrayOverlaps(const Document &,const QVector<QTransform> &); }
namespace trace::ArtworkRenderer {
void paint(const Document &document,QPainter *painter,const QRectF &visible,
           const QVector<QRectF> &bounds,const Document::CutPieces &preview={});
QRectF mixedStrokeBounds(const Item &item);
void paintItem(QPainter *painter,const Item &item);
}
