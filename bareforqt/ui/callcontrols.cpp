#include "callcontrols.h"
#include "widgets.h"

#include <QtWidgets>

CallControls::CallControls()
{
    auto *actions = new QHBoxLayout(this);
        actions->setContentsMargins(0, 0, 0, 0);
    accept = button(tr("接听"), actions, true);
    acceptVideo = button(tr("视频接听"), actions);
    mute = button(tr("静音"), actions);
    hold = button(tr("保持"), actions);
    keypad = button(tr("键盘"), actions);
    transfer = button(tr("转接"), actions);
    hangup = button(tr("挂断"), actions);
    hangup->setProperty("danger", true);

    connect(accept, &QPushButton::clicked, this, [this] { request(SipAction::Answer); });
    connect(acceptVideo, &QPushButton::clicked, this, [this] { request(SipAction::Answer, true); });
    connect(hangup, &QPushButton::clicked, this, [this] { request(SipAction::Hangup); });
    connect(mute, &QPushButton::clicked, this, [this] { request(SipAction::Mute, !call.muted); });
    connect(hold, &QPushButton::clicked, this, [this] { request(SipAction::Hold, !call.held); });
    connect(keypad, &QPushButton::clicked, this, &CallControls::showKeypad);
    connect(transfer, &QPushButton::clicked, this, &CallControls::transferCall);
}

void CallControls::setCall(const SipCall &snapshot, bool videoAvailable)
{
    call = snapshot;
    if (keypadReceived && call.id == keypadCallId)
        keypadReceived->setText(call.receivedDigits.isEmpty() ? tr("尚未收到 DTMF") :
            tr("已接收：%1").arg(call.receivedDigits));
    const bool active = !call.id.isEmpty();
    accept->setVisible(call.incoming);
    acceptVideo->setVisible(call.incoming && videoAvailable);
    hangup->setEnabled(active);
    hangup->setText(call.incoming ? tr("拒接") : tr("挂断"));
    mute->setText(call.muted ? tr("取消静音") : tr("静音"));
    hold->setText(call.held ? tr("恢复") : tr("保持"));
    for (auto *control : {mute, hold, transfer})
        control->setEnabled(call.established);
    keypad->setEnabled(call.established && !call.held);
}

void CallControls::request(SipAction action, bool flag)
{
    if (!call.id.isEmpty())
        emit actionRequested(action, call.id, {}, flag);
}

void CallControls::showKeypad()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("DTMF 通话键盘"));
    auto *keys = new QGridLayout(&dialog);
    const QString digits = "123A456B789C*0#D";
    keypadCallId = call.id;
    keypadReceived = new QLabel(call.receivedDigits.isEmpty() ? tr("尚未收到 DTMF") :
        tr("已接收：%1").arg(call.receivedDigits));
    keypadReceived->setWordWrap(true);
    keypadReceived->setTextInteractionFlags(Qt::TextSelectableByMouse);
    keys->addWidget(keypadReceived, 0, 0, 1, 4);
    const QString id = call.id;
    for (int index = 0; index < digits.size(); ++index) {
        const QString digit(digits.at(index));
        auto *key = new QPushButton(digit);
        keys->addWidget(key, 1 + index / 4, index % 4);
        auto *shortcut = new QShortcut(QKeySequence(digit), &dialog);
        shortcut->setAutoRepeat(false);
        connect(shortcut, &QShortcut::activated, key, &QPushButton::click);
        connect(key, &QPushButton::clicked, &dialog, [this, id, digit] {
            if (digitInProgress || call.id != id || !call.established || call.held)
                return;
            digitInProgress = true;
            emit actionRequested(SipAction::Digit, id, digit, false);
            QTimer::singleShot(150, this, [this, id] {
                emit actionRequested(SipAction::Digit, id, {}, false);
                digitInProgress = false;
            });
        });
    }
    dialog.exec();
}

void CallControls::transferCall()
{
    const auto id = call.id;
    bool ok;
    const auto value = QInputDialog::getText(this, tr("转接通话"),
         tr("号码或 SIP URI"), QLineEdit::Normal, {}, &ok).trimmed();
    if (ok && !value.isEmpty())
        emit actionRequested(SipAction::Transfer, id, value, false);
}
