#include "tray.h"

#include <QApplication>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QWidget>

Tray::Tray(QWidget *window, const std::function<void()> &quit)
    : window(window), icon(new QSystemTrayIcon(QApplication::windowIcon(), window))
{
    icon->setToolTip("BareForQt");
    auto *menu = new QMenu(window);
    auto *show = menu->addAction(QObject::tr("打开 BareForQt"));
    auto *exit = menu->addAction(QObject::tr("退出"));
    QObject::connect(show, &QAction::triggered, window, [this] { showWindow(); });
    QObject::connect(exit, &QAction::triggered, window, quit);
    QObject::connect(icon, &QSystemTrayIcon::activated, window, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            showWindow();
    });
    QObject::connect(icon, &QSystemTrayIcon::messageClicked, window, [this] { showWindow(); });
    icon->setContextMenu(menu);
    icon->show();
}

bool Tray::available() const
{
    return QSystemTrayIcon::isSystemTrayAvailable() && icon->isVisible();
}

void Tray::notifyIncoming(const QString &caller)
{
    if (available() && !window->isVisible() && QSystemTrayIcon::supportsMessages())
        icon->showMessage(QObject::tr("来电"), caller, QSystemTrayIcon::Information, 5000);
}

void Tray::showWindow()
{
    window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
    window->show();
    window->raise();
    window->activateWindow();
}
