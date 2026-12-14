#pragma once
#include "sip/types.h"
#include <QVariant>

class CallHistory {
public:
    CallHistory();
    void record(const SipCall &call);
    const QVariantList &entries() const { return history; }

private:
    QVariantList history;
};
