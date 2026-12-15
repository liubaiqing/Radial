#pragma once
#include <QVariantMap>

namespace trace::brand {
inline const QString product=QStringLiteral("Trace");
inline const QString title=QStringLiteral("迹线 ")+product;
inline QVariantMap resources()
{
    return {{"title",title},{"product",product},{"version",QStringLiteral(TRACE_VERSION)},
            {"logo","spline"},{"projectFilter",QStringLiteral("迹线工程 (*.trace)")}};
}
}
