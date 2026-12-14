#pragma once
#include "sip/types.h"
#include "sip/devices.h"

#include <QWidget>
#include <functional>

class AccountSettings : public QWidget {
public:
    AccountSettings(QStringList &accounts, int &selectedAccount, const QVector<SipAccount> &live, const DeviceCatalog &catalog,
                    const std::function<void()> &refresh, QWidget *parent = nullptr);
};
