#pragma once
#include <QVariantMap>

namespace trace {
class Document;
QVariantMap libraryCommand(Document &doc,const QVariantMap &request);
}
