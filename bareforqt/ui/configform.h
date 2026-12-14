#pragma once
#include <QWidget>
#include "sip/devices.h"

class ConfigForm : public QWidget {
public:
    ConfigForm(QStringList &config, const QString &group, const QString &label, const QStringList &activeModules,
               const DeviceCatalog &catalog,
               QWidget *parent = nullptr);

private:
    void showModuleList(QStringList &config);
};
