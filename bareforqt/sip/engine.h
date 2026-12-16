#pragma once

#include "types.h"
#include "devices.h"
#include "videodisplay.h"

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QThread>
#include <QSet>
#include <QVector>
#include <optional>

struct mqueue;
struct tmr;
struct call;
struct play;

class SipEngine : public QThread {
    Q_OBJECT
public:
    explicit SipEngine(QString directory);
    ~SipEngine() override;
    bool send(SipAction action, const QString &id = {}, const QString &value = {}, bool flag = false);
    void shutdown();
    VideoFrames framesFor(quintptr stream);

signals:
    void ready(bool audio, bool video);
    void snapshot(QVector<SipAccount> accounts, QVector<SipCall> calls);
    void ended(SipCall call);
    void modulesLoaded(QStringList modules);
    void restartRejected();
    void accountUpdate(QString message);
    void videoStatus(QString message);
    void deviceCatalogReady(DeviceCatalog catalog);
    void problem(QString message);

protected:
    void run() override;

private:
    struct Request {
        SipAction action;
        QByteArray id;
        QByteArray value;
        bool flag;
    };
    void publish();
    void playCallTone(struct play **playback, const char *key, bool ring);
    void updateRinging(const QVector<SipCall> &calls);
    void applyAccountChanges();
    void closeCall(struct call *call, const QString &reason);
    void execute(const Request &request);
    static void receive(int, void *data, void *context);
    static void tick(void *context);

    QString directory;
    QStringList runtimeAccounts, publishedModules;
    std::optional<QStringList> pendingAccounts;
    bool accountUpdateDeferred = false, sendVideo = false;
    QMutex queueMutex;
    VideoDisplay videoDisplay;
    mqueue *queue = nullptr;
    QSet<Request *> pending;
    QHash<QString, bool> muted;
    QMutex receivedDigitsMutex;
    QHash<QString, QString> receivedDigits;
    QSet<QString> sendingDigits;
    struct play *ringPlayback = nullptr, *hangupPlayback = nullptr;
    bool handlesCallTones = false, ringing = false, playHangup = false;
    QSet<QString> answeredIncoming, connectedCalls, rejectedIncoming, connectedVideoCalls;
    QString closedCall;
    bool stopping = false;
    struct tmr *snapshotTimer = nullptr;
};
