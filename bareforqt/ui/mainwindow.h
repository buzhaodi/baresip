#pragma once
#include "sip/engine.h"
#include "storage/callhistory.h"
#include "storage/callrecorder.h"
#include "tray.h"
#include <QHash>
#include <QMainWindow>
#include <QSet>

class SettingsPage;
class DialerPage;
class CallPage;
class QStackedWidget;
class QButtonGroup;
class QLabel;
class QDialog;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void restart();
    void quit();
    void openCalls();
    void toggleRecording(const SipCall &call);
    void startRecording(const SipCall &call, bool automatic);
    void stopRecording(const QString &id);
    void stopRecordings();
    void updateIncomingDialogs(const QVector<SipCall> &calls);
    QDialog *showIncomingDialog(const SipCall &call);

    SipEngine engine;
    CallHistory history;
    QHash<QString, CallRecorder *> recorders;
    QSet<QString> establishedCalls;
    QHash<QString, QStringList> savedRecordings;
    QHash<CallRecorder *, QString> recordingHistoryIds;
    Tray tray;
    QHash<QString, QDialog *> incomingDialogs;
    SettingsPage *settings;
    DialerPage *dialer;
    CallPage *callsPage;
    QStackedWidget *pages;
    QButtonGroup *navigation;
    QLabel *registration;
    bool noCalls = true, restartPending = false, exiting = false, videoAvailable = false;
};
