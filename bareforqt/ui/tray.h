#pragma once
#include <functional>

#include <QString>

class QSystemTrayIcon;
class QWidget;

class Tray {
public:
    Tray(QWidget *window, const std::function<void()> &quit);
    bool available() const;
    void notifyIncoming(const QString &caller);
    void showWindow();

private:
    QWidget *window;
    QSystemTrayIcon *icon;
};
