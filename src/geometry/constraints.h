#pragma once
#include <QString>
#include <QStringList>
namespace trace {
class Document;
QStringList constraintOptions(const Document &doc);
QString setConstraint(Document &doc,const QString &mode);
void applyConstraints(Document &doc, bool preview=false);
}
