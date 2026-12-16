#pragma once
#include "sip/types.h"
#include <QWidget>
#include <QSet>

struct VideoFrames;
class CallControls;
class VideoView;
class QLabel;
class QSlider;
class QComboBox;
class QListWidget;
class QPushButton;

class CallPage : public QWidget {
    Q_OBJECT
public:
    CallPage();
    void setCalls(const QVector<SipCall> &calls);
    void selectCall(const QString &id);
    void setVideoAvailable(bool available);
    void forgetCall(const QString &id);
    quintptr videoStream() const;
    void showFrames(const VideoFrames &frames);
    void setRecording(const QString &id, bool active, bool saving);
    SipCall activeCall() const;

signals:
    void newCall();
    void recordingRequested(const SipCall &call);
    void actionRequested(SipAction action, QString id, QString value, bool flag);

private:
    void refreshCall();
    void send(SipAction action, const QString &value = {}, bool flag = false);

    CallControls *controls;
    VideoView *picture;
    QListWidget *callList;
    QLabel *callHeading, *caller, *avatar, *state, *addressLabel, *codecLabel, *dtmfLabel;
    QComboBox *output;
    QPushButton *recordButton;
    QSlider *mic, *speaker;
    QVector<SipCall> currentCalls;
    QString selected;
    QStringList lastOutputs;
    QHash<QString, QString> outputChoices;
    QSet<QString> recordingCalls, savingCalls;
    bool videoAvailable = false;
};
