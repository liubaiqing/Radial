#pragma once
#include <QVariantMap>

namespace trace::brand {
inline const QString product=QStringLiteral("Radial");
inline const QString title=product;
inline QVariantMap resources()
{
    return {{"title",title},{"product",product},{"version",QStringLiteral(TRACE_VERSION)},
            {"suffix","radial"},{"saveFilter",QStringLiteral("Radial 工程 (*.radial)")},
            {"projectFilter",QStringLiteral("Radial 工程 (*.radial *.trace)")}};
}
}
