#pragma once
#include <QWidget>
#include "sip/devices.h"

class QLabel;
class QListWidget;

class ConfigForm : public QWidget {
public:
    ConfigForm(QStringList &config, const QString &group, const QString &label, const QStringList &activeModules,
               const DeviceCatalog &catalog,
               QWidget *parent = nullptr);

    void setActiveModules(const QStringList &activeModules);

private:
    QLabel *moduleState = nullptr;
    QLabel *loadedHeading = nullptr;
    QListWidget *loadedList = nullptr;
    QString moduleName;
    bool moduleBuilt = false;
    void showModuleList(QStringList &config);
};
