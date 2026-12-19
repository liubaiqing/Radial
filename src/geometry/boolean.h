#pragma once
#include <QString>
namespace trace {
class Document;
struct Item;
bool booleanCandidate(const Document &doc,const Item &item);
bool closedContour(const Item &item);
QString booleanSelection(Document &document,const QString &mode);
}
