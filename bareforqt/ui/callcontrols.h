#pragma once
#include "sip/types.h"
#include <QWidget>

class QPushButton;

class CallControls : public QWidget {
    Q_OBJECT
public:
    CallControls();
    void setCall(const SipCall &call, bool videoAvailable);

signals:
    void actionRequested(SipAction action, QString id, QString value, bool flag);

private:
    void request(SipAction action, bool flag = false);
    void showKeypad();
    void transferCall();
    SipCall call;
    QPushButton *accept, *acceptVideo, *mute, *hold, *keypad, *transfer, *hangup;
};
