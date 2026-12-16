#pragma once
#include "sip/types.h"
#include <QVariant>

class CallHistory {
public:
    CallHistory();
    QString record(const SipCall &call, const QStringList &recordings);
    bool addRecording(const QString &id, const QString &path);
    void remove(const QString &id);
    const QVariantList &entries() const { return history; }

private:
    void save() const;
    QVariantList history;
};
