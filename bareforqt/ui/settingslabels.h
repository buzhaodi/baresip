#pragma once
#include <QString>

QString fieldLabel(const QString &key);
QString optionLabel(const QString &value);

struct ModuleNotes {
    QString purpose;
    QString impact;
};
ModuleNotes moduleNotes(const QString &name);
