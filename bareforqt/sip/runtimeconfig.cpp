#include "runtimeconfig.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

QByteArray runtimeConfig(const QByteArray &original)
{
    QByteArray result;
    QString modulePath;
    bool accountLoader = false;
    const QRegularExpression setting(R"(^(module_path|module_app|module_tmp|module)\s+(\S+))");
    const QStringList competing = {"gtk", "stdio", "cons", "wincons", "evdev"};
    for (const QByteArray &line : original.split('\n')) {
        const auto entry = setting.match(QString::fromUtf8(line).trimmed());
        if (entry.hasMatch()) {
            const auto key = entry.captured(1);
            const auto value = entry.captured(2);
            const auto name = QFileInfo(value).baseName();
            if (key == "module_path") {
                modulePath = value;
                continue;
            }
            if (competing.contains(name))
                continue;
            accountLoader |= name == "account";
        }
        result += line + '\n';
    }
    if (modulePath.isEmpty() || !QFileInfo(modulePath).isDir())
        modulePath = QString::fromUtf8(BAREFORQT_MODULE_DIR);
    result.prepend("module_path " + QFile::encodeName(modulePath) + '\n');
    if (!accountLoader)
        result += "module_app account.so\n";
    return result;
}
