#pragma once
#include "core/document.h"
namespace trace::ArtworkRenderer {
void paint(const Document &document,QPainter *painter,const QRectF &visible,
           const QVector<QRectF> &bounds,const Document::CutPieces &preview={});
void paintItem(QPainter *painter,const Item &item);
}
