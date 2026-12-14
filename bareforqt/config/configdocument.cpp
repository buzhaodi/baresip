#include "configdocument.h"
#include <QRegularExpression>

namespace ConfigDocument {
namespace {
const QRegularExpression setting(R"(^([ \t]*)([\w-]+)([ \t]+)(.*)$)");
const QRegularExpression inlineComment(R"(([ \t]+#.*)$)");

QString valueOf(const QString &tail)
{
    return tail.left(inlineComment.match(tail).hasMatch() ? inlineComment.match(tail).capturedStart()
                                                          : tail.size()).trimmed();
}

} // namespace

QStringList values(const QStringList &lines, const QString &key)
{
    QStringList found;
    for (const auto &line : lines) {
        const auto match = setting.match(line);
        if (match.captured(2) == key)
            found << valueOf(match.captured(4));
    }
    return found;
}

void setValues(QStringList &lines, const QString &key, const QStringList &replacement)
{
    int index = 0;
    int after = -1;
    for (int row = 0; row < lines.size();) {
        const auto match = setting.match(lines.at(row));
        if (match.captured(2) != key) {
            ++row;
            continue;
        }
        if (index < replacement.size()) {
            if (valueOf(match.captured(4)) != replacement.at(index)) {
                const auto comment = inlineComment.match(match.captured(4)).captured();
                lines[row] = match.captured(1) + key + match.captured(3)
                           + replacement.at(index) + comment;
            }
            ++index;
            after = ++row;
        } else {
            const auto comment = inlineComment.match(match.captured(4)).captured();
            if (comment.isEmpty())
                lines.removeAt(row);
            else
                lines[row++] = comment;
        }
    }
    if (after < 0) {
        after = lines.size();
        if (after && lines.constLast().isEmpty())
            --after;
    }
    while (index < replacement.size())
        lines.insert(after++, key + "\t" + replacement.at(index++));
}

bool hasInvalidLine(const QStringList &lines)
{
    for (const auto &line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty() && !trimmed.startsWith(u'#') && !setting.match(line).hasMatch())
            return true;
    }
    return false;
}
} // namespace ConfigDocument
