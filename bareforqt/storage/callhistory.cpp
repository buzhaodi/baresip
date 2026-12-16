#include "callhistory.h"

#include <QDateTime>
#include <QSettings>
#include <QUuid>

CallHistory::CallHistory()
    : history(QSettings().value("recentCalls").toList())
{
    bool changed = false;
    for (auto &value : history) {
        auto entry = value.toMap();
        if (entry.value("id").toString().isEmpty()) {
            entry.insert("id", QUuid::createUuid().toString());
            value = entry;
            changed = true;
        }
    }
    if (changed)
        save();
}

QString CallHistory::record(const SipCall &call, const QStringList &recordings)
{
    const auto id = QUuid::createUuid().toString();
    QVariantMap entry;
    entry.insert("id", id);
    entry.insert("address", call.address);
    entry.insert("name", call.name);
    entry.insert("outgoing", call.outgoing);
    entry.insert("videoCall", call.videoCall);
    entry.insert("outcome", static_cast<int>(call.outcome));
    entry.insert("seconds", call.seconds);
    entry.insert("recordings", recordings);
    entry.insert("date", QDateTime::currentDateTime());
    history.prepend(entry);
    while (history.size() > 100)
        history.removeLast();
    save();
    return id;
}

bool CallHistory::addRecording(const QString &id, const QString &path)
{
    for (auto &value : history) {
        auto entry = value.toMap();
        if (entry.value("id").toString() != id)
            continue;
        auto recordings = entry.value("recordings").toStringList();
        recordings.append(path);
        entry.insert("recordings", recordings);
        value = entry;
        save();
        return true;
    }
    return false;
}

void CallHistory::remove(const QString &id)
{
    for (auto it = history.begin(); it != history.end(); ++it) {
        if (it->toMap().value("id").toString() != id)
            continue;
        history.erase(it);
        save();
        return;
    }
}

void CallHistory::save() const
{
    QSettings().setValue("recentCalls", history);
}
