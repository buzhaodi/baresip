#pragma once
#include <QStringList>

namespace ConfigDocument {
QStringList values(const QStringList &lines, const QString &key);
void setValues(QStringList &lines, const QString &key, const QStringList &replacement);
bool hasInvalidLine(const QStringList &lines);
}
