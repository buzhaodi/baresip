#pragma once
#include "sip/types.h"

#include <QVariant>
#include <QWidget>

class QLabel;
class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;

class DialerPage : public QWidget {
    Q_OBJECT
public:
    DialerPage();
    void setAccounts(const QVector<SipAccount> &accounts);
    void setCapabilities(bool audio, bool video);
    void setVideoStatus(const QString &message);
    void setHistory(const QVariantList &history);

signals:
    void dialRequested(QString account, QString address, bool video);
    void historyRemovalRequested(const QString &id);
    void accountStatusChanged(QString status, bool registered);

private:
    void dial(bool video);
    void refreshDialButtons();
    void publishAccountStatus();
    void refreshHistory();
    void refreshHistoryActions();
    void redial(const QString &address);
    void playRecording(const QStringList &files, QPushButton *playButton);
    void openRecording(const QString &path);
    QVariantMap selectedEntry() const;
    QString accountText(const SipAccount &account) const;

    QVector<SipAccount> liveAccounts;
    QComboBox *accounts;
    QLineEdit *target;
    QListWidget *recent;
    QLineEdit *historySearch;
    QComboBox *historyFilter;
    QList<QPushButton *> redialButtons;
    QPushButton *removeButton;
    QVariantList history;
    QPushButton *audioDial, *videoDial;
    QString videoStatus;
    QLabel *videoHint;
    bool audioAvailable = false, videoAvailable = false;
};
