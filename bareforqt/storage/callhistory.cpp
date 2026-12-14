#include "callhistory.h"

#include <QDateTime>
#include <QSettings>

CallHistory::CallHistory()
    : history(QSettings().value("recentCalls").toList())
{
}

void CallHistory::record(const SipCall &call)
{
    QVariantMap entry;
    entry.insert("address", call.address);
    entry.insert("name", call.name);
    entry.insert("outgoing", call.outgoing);
    entry.insert("status", call.status);
    entry.insert("date", QDateTime::currentDateTime());
    history.prepend(entry);
    while (history.size() > 100)
        history.removeLast();
    QSettings().setValue("recentCalls", history);
}
