#pragma once
#include <QString>
namespace trace {
class Document;
struct Item;
bool closedContour(const Item &item);
QString booleanSelection(Document &document,const QString &mode);
}
