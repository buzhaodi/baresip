#pragma once
#include <QRegularExpression>
#include <QStringList>

namespace AccountDocument {
struct AccountLine {
    QString displayName;
    QString address;
    QString parameters;

    QString serialize() const;
};

AccountLine parse(const QString &line);
QRegularExpressionMatch matchUri(const QString &uri);
QString parameterValue(const QString &tail, const QString &key);
QString setParameter(QString tail, const QString &key, const QString &value);
bool hasInvalidAddress(const QStringList &lines);
}
