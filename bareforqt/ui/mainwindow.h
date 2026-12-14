#pragma once
#include "sip/engine.h"
#include "storage/callhistory.h"
#include <QMainWindow>

class SettingsPage;
class DialerPage;
class CallPage;
class QStackedWidget;
class QButtonGroup;
class QLabel;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(const QString &path);

private:
    void restart();
    void openCalls();

    SipEngine engine;
    CallHistory history;
    SettingsPage *settings;
    DialerPage *dialer;
    CallPage *callsPage;
    QStackedWidget *pages;
    QButtonGroup *navigation;
    QLabel *registration;
    bool noCalls = true, restartPending = false;
};
