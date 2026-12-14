#include "accountdocument.h"

extern "C" {
#include <re.h>
}

namespace AccountDocument {
namespace {
const QRegularExpression addressLine(R"(^\s*(.*?)\s*<([^>]*)>(.*)$)");
const QRegularExpression accountUri(
    R"(^(sips?):(?:([^@;]*)@)?(\[[^]]*\](?::\d*)?|[^;?]*)((?:[;?].*)?)$)",
    QRegularExpression::CaseInsensitiveOption);
const QRegularExpression accountParameter(R"(;([\w-]+)=(?:"(?:\\.|[^"\\])*"|[^;]*))");

} // namespace

AccountLine parse(const QString &line)
{
    const auto match = addressLine.match(line);
    if (match.hasMatch())
        return {match.captured(1), match.captured(2), match.captured(3)};
    const int semicolon = line.indexOf(u';');
    if (semicolon < 0)
        return {QString(), line, QString()};
    return {QString(), line.left(semicolon), line.mid(semicolon)};
}

QString AccountLine::serialize() const
{
    return (displayName.isEmpty() ? QString() : displayName + " ") + "<" + address + ">" + parameters;
}

QRegularExpressionMatch matchUri(const QString &uri)
{
    return accountUri.match(uri);
}

QString parameterValue(const QString &tail, const QString &key)
{
    auto entries = accountParameter.globalMatch(tail);
    while (entries.hasNext()) {
        const auto match = entries.next();
        if (match.captured(1) == key)
            return match.captured().section(u'=', 1);
    }
    return {};
}

QString setParameter(QString tail, const QString &key, const QString &value)
{
    auto entries = accountParameter.globalMatch(tail);
    const QString replacement = value.isEmpty() ? QString() : ";" + key + "=" + value;
    while (entries.hasNext()) {
        const auto match = entries.next();
        if (match.captured(1) == key) {
            tail.replace(match.capturedStart(), match.capturedLength(), replacement);
            return tail;
        }
    }
    return tail + replacement;
}

bool hasInvalidAddress(const QStringList &lines)
{
    for (const auto &line : lines) {
        const auto data = line.trimmed().toUtf8();
        if (data.isEmpty() || data.startsWith('#'))
            continue;
        struct pl input;
        struct sip_addr address;
        pl_set_str(&input, data.constData());
        if (sip_addr_decode(&address, &input) || !pl_isset(&address.uri.host))
            return true;
    }
    return false;
}
} // namespace AccountDocument
