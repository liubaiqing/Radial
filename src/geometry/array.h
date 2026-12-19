#pragma once
#include <QVariantMap>
#include <QTransform>
#include <QVector>

namespace trace {
class Document;
QString arrayTransforms(const Document &doc,const QVariantMap &request,QVector<QTransform> &transforms);
bool arrayOverlaps(const Document &doc,const QVector<QTransform> &steps);
QString arraySelection(Document &doc,const QVariantMap &request,bool *overlap=nullptr);
}
