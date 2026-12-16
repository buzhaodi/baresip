#pragma once
#include "sip/types.h"
#include <QWidget>
#include <QPointer>

class QPushButton;
class QLabel;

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
    QPointer<QLabel> keypadReceived;
    QString keypadCallId;
    bool digitInProgress = false;
    QPushButton *accept, *acceptVideo, *mute, *hold, *keypad, *transfer, *hangup;
};
