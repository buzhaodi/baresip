#include "runtimeconfig.h"
#include "config/configdocument.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

QByteArray runtimeConfig(const QByteArray &original)
{
    QByteArray result;
    QString modulePath;
    bool accountLoader = false;
    QSet<QByteArray> configuredTones;
    const QRegularExpression setting(R"(^(module_path|module_app|module_tmp|module)\s+(\S+))");
    const QStringList competing = {"gtk", "stdio", "cons", "wincons", "evdev", "sndfile"};
    const QRegularExpression tone(R"(^(ring_aufile|hangup_aufile)\s+\S)");
    for (const QByteArray &line : original.split('\n')) {
        const auto text = QString::fromUtf8(line).trimmed();
        const auto toneEntry = tone.match(text);
        if (toneEntry.hasMatch()) {
            const auto key = toneEntry.captured(1);
            const auto value = ConfigDocument::values({text}, key).value(0);
            if (!value.isEmpty()) {
                configuredTones.insert(key.toUtf8());
                result += key.toUtf8() + ' ';
                if (value.startsWith(u'"'))
                    result += value.toUtf8() + '\n';
                else
                    result += '"' + value.toUtf8() + "\"\n";
            }
            continue;
        }
        const auto entry = setting.match(text);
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
    if (!configuredTones.contains("ring_aufile"))
        result += "ring_aufile \"" BAREFORQT_SOUND_DIR "/ring.wav\"\n";
    if (!configuredTones.contains("hangup_aufile"))
        result += "hangup_aufile \"" BAREFORQT_SOUND_DIR "/hangup.wav\"\n";
    return result;
}
