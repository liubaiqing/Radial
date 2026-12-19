#pragma once
#include <QVariantMap>
#include <QTransform>
#include <QVector>

namespace trace {
class Document;
QString arrayTransforms(const Document &doc,const QVariantMap &request,QVector<QTransform> &transforms);
using OverlapCheck=bool (*)(const Document &,const QVector<QTransform> &);
QString arraySelection(Document &doc,const QVariantMap &request,bool *overlap=nullptr,OverlapCheck check=nullptr);
}
