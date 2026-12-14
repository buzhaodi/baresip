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
    void accountStatusChanged(QString status, bool registered);

private:
    void dial(bool video);
    void refreshDialButtons();
    void publishAccountStatus();
    QString accountText(const SipAccount &account) const;

    QVector<SipAccount> liveAccounts;
    QComboBox *accounts;
    QLineEdit *target;
    QListWidget *recent;
    QPushButton *audioDial, *videoDial;
    QString videoStatus;
    QLabel *videoHint;
    bool audioAvailable = false, videoAvailable = false;
};
