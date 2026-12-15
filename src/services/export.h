#pragma once
#include "core/document.h"

namespace trace {
bool writeArtwork(const Document &document,const QString &title,
                  const QString &path, const QString &scope, int dpi, bool transparentBackground,
                       const QRectF &crop);
}
