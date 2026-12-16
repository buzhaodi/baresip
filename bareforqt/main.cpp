#include "ui/mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QIcon>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("BareForQt");
    app.setOrganizationName("BareForQt");
    app.setWindowIcon(QIcon(":/bareforqt/app-icon.png"));
    QFile theme(":/bareforqt/theme.qss");
    if (theme.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(theme.readAll()));
    QCommandLineParser parser;
    parser.setApplicationDescription(QObject::tr("Baresip 桌面软电话"));
    parser.addHelpOption();
    QCommandLineOption config({"f", "config"}, QObject::tr("Baresip 配置目录"), "path",
                             QDir::home().filePath(".baresip"));
    parser.addOption(config);
    parser.process(app);
    MainWindow window(QDir(parser.value(config)).absolutePath());
    window.show();

    return app.exec();
}
