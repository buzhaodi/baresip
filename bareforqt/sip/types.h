#pragma once
#include <QStringList>

struct SipAccount {
    QString address;
    QString name;
    QString status;
};

struct SipCall {
    QString id, address, name, status, codec, videoCodec;
    quintptr video = 0;
    unsigned seconds = 0;
    bool incoming = false, established = false, outgoing = false;
    bool promptIncoming = false, offeredVideo = false;
    bool held = false, muted = false;
    int micGain = -1, speakerGain = -1;
    QStringList outputs;
};

enum class SipAction { Dial, Answer, Hangup, Mute, Hold, Digit, Transfer, Output, Gain, UpdateAccounts, ScanDevices, Stop };
