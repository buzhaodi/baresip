#pragma once
#include "sip/engine.h"
#include "storage/callhistory.h"
#include "tray.h"
#include <QSet>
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

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void restart();
    void quit();
    void openCalls();

    SipEngine engine;
    CallHistory history;
    Tray tray;
    QSet<QString> incoming;
    SettingsPage *settings;
    DialerPage *dialer;
    CallPage *callsPage;
    QStackedWidget *pages;
    QButtonGroup *navigation;
    QLabel *registration;
    bool noCalls = true, restartPending = false, exiting = false;
};
