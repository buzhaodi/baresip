#pragma once
#include "sip/types.h"
#include <QWidget>

class CallControls;
class VideoView;
class QLabel;
class QSlider;
class QComboBox;
class QListWidget;

class CallPage : public QWidget {
    Q_OBJECT
public:
    CallPage();
    void setCalls(const QVector<SipCall> &calls);
    void setVideoAvailable(bool available);
    void forgetCall(const QString &id);
    quintptr videoStream() const;
    void showFrame(const QImage &frame);

signals:
    void newCall();
    void actionRequested(SipAction action, QString id, QString value, bool flag);

private:
    SipCall activeCall() const;
    void refreshCall();
    void send(SipAction action, const QString &value = {}, bool flag = false);

    CallControls *controls;
    VideoView *picture;
    QListWidget *callList;
    QLabel *callHeading, *caller, *avatar, *state, *addressLabel, *codecLabel;
    QComboBox *output;
    QSlider *mic, *speaker;
    QVector<SipCall> currentCalls;
    QString selected;
    QStringList lastOutputs;
    QHash<QString, QString> outputChoices;
    bool videoAvailable = false;
};
