#pragma once
#include <QVariantMap>
namespace trace {
class Document;
QString editPath(Document &doc,const QVariantMap &request);
}
