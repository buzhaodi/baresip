#pragma once
#include <QStringList>

struct SipAccount {
    QString address;
    QString name;
    QString status;
};

inline bool isDtmfDigit(char digit)
{
    return (digit >= '0' && digit <= '9') || digit == '*' || digit == '#'
        || (digit >= 'A' && digit <= 'D');
}

enum class CallOutcome { Unknown = 0, Missed = 1, Rejected = 2, Answered = 3, OutgoingFailed = 4 };

struct SipCall {
    QString id, address, localAddress, name, status, codec, videoCodec, receivedDigits;
    quintptr video = 0, audio = 0;
    unsigned seconds = 0;
    CallOutcome outcome = CallOutcome::Unknown;
    bool incoming = false, established = false, outgoing = false;
    bool promptIncoming = false, offeredVideo = false, videoCall = false;
    bool held = false, muted = false;
    int micGain = -1, speakerGain = -1;
    QStringList outputs;
};

enum class SipAction { Dial, Answer, Hangup, Mute, Hold, Digit, Transfer, Output, Gain, UpdateAccounts, ScanDevices, Stop };
