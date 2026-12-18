#pragma once
#include <QVariantMap>

namespace trace {
class Document;
QVariantMap pathAction(const Document &doc, QString id, int node);
QString joinPaths(Document &doc, QString id, int node, QString otherId, int otherNode);
QString openPath(Document &doc, QString id, int node);
}
