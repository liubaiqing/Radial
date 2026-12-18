#pragma once
#include <QVariantMap>
#include <QTransform>
#include <QVector>

namespace trace {
class Document;
QString arrayTransforms(const Document &doc,const QVariantMap &request,QVector<QTransform> &transforms);
QString arraySelection(Document &doc,const QVariantMap &request);
}
