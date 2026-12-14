#pragma once
#include <QWidget>

class ConfigForm : public QWidget {
public:
    ConfigForm(QStringList &config, const QString &group, const QString &label, const QStringList &activeModules,
               QWidget *parent = nullptr);

private:
    void showModuleList(QStringList &config);
};
