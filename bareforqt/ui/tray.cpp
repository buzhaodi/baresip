#include "tray.h"

#include <QApplication>
#include <QFont>
#include <QMenu>
#include <QPainter>
#include <QSystemTrayIcon>
#include <QWidget>

namespace {
QIcon appIcon()
{
    QPixmap mark(64, 64);
    mark.fill(Qt::transparent);
    QPainter painter(&mark);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(QColor("#0753ed"));
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(QRectF(3, 3, 58, 58), 15, 15);
    QFont font = QApplication::font();
    font.setPixelSize(38);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(Qt::white);
    painter.drawText(mark.rect(), Qt::AlignCenter, "B");
    return QIcon(mark);
}
}

Tray::Tray(QWidget *window, const std::function<void()> &quit)
    : window(window), icon(new QSystemTrayIcon(appIcon(), window))
{
    window->setWindowIcon(icon->icon());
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
