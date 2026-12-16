#pragma once

#include "sip/types.h"
#include "sip/devices.h"
#include "config/configstore.h"

#include <QWidget>
#include <QStringList>

class QLabel;
class QPushButton;
class QTreeWidget;
class QScrollArea;

struct RecordingOptions {
    QString directory;
    bool automatic = false;
    bool stereo = false;

    bool operator==(const RecordingOptions &other) const
    {
        return directory == other.directory && automatic == other.automatic && stereo == other.stereo;
    }
};

class SettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit SettingsPage(const QString &path, QWidget *parent = nullptr);
    void load();
    const RecordingOptions &recordingOptions() const { return savedRecording; }
    void setAccounts(const QVector<SipAccount> &accounts);
    void setIdle(bool idle);
    void setAccountUpdate(const QString &message);
    void setDeviceCatalog(const DeviceCatalog &devices);
    void setModules(const QStringList &modules);

signals:
    void applyRequested();
    void accountsSaved(QString contents);
    void scanDevicesRequested();

private:
    void showSection();
    void save();
    QWidget *recordingPage();

    ConfigStore store;
    RecordingOptions savedRecording, draftRecording;
    QStringList config, accounts;
    QVector<SipAccount> sipAccounts;
    QTreeWidget *sections;
    QScrollArea *details;
    QLabel *status;
    QPushButton *applyButton;
    int selectedAccount = -1;
    QStringList activeModules;
    DeviceCatalog catalog;
    bool idle = true, applyPending = false;
};
