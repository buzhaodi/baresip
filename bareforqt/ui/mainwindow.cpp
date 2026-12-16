#include "mainwindow.h"
#include "callpage.h"
#include "dialerpage.h"
#include "settingspage.h"
#include "widgets.h"

#include <QtWidgets>
#include <QUuid>
#include <QRegularExpression>

namespace {
QString recordingParty(QString uri)
{
    static const QRegularExpression scheme(R"(^sips?:)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression unsafe(R"([^\p{L}\p{N}_.+\-]+)");
    uri.remove(scheme);
    uri = uri.section(u'@', 0, 0).section(u';', 0, 0).section(u':', 0, 0);
    uri.replace(unsafe, "_");
    return uri.left(28);
}
}

MainWindow::MainWindow(const QString &path) : engine(path), tray(this, [this] { quit(); })
{
    setWindowTitle(tr("BareForQt"));
    resize(1220, 760);
    setMinimumSize(770, 580);

    auto *root = new QWidget;
    root->setObjectName("workspace");
    setCentralWidget(root);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *header = new QWidget;
    header->setObjectName("header");
    auto *bar = new QHBoxLayout(header);
    bar->setContentsMargins(20, 11, 20, 11);
    auto *brandIcon = new QLabel;
    brandIcon->setPixmap(windowIcon().pixmap(QSize(36, 36), devicePixelRatioF()));
    brandIcon->setFixedSize(36, 36);
    brandIcon->setAlignment(Qt::AlignCenter);
    bar->addWidget(brandIcon);
    bar->addWidget(title("BareForQt", "brand"));
    bar->addStretch();
    navigation = new QButtonGroup(this);
    for (const auto &label : {tr("拨号"), tr("通话"), tr("设置")}) {
        auto *tab = new QToolButton;
        tab->setText(label);
        tab->setCheckable(true);
        navigation->addButton(tab, navigation->buttons().size());
        bar->addWidget(tab);
    }
    bar->addStretch();
    registration = title(tr("正在启动 SIP 引擎…"), "badge");
    bar->addWidget(registration);
    layout->addWidget(header);
    pages = new QStackedWidget;
    layout->addWidget(pages, 1);
    dialer = new DialerPage;
    callsPage = new CallPage;
    pages->addWidget(dialer);
    pages->addWidget(callsPage);
    settings = new SettingsPage(path);
    pages->addWidget(settings);
    settings->load();
    navigation->button(0)->setChecked(true);
    connect(navigation, &QButtonGroup::idClicked, pages, &QStackedWidget::setCurrentIndex);
    connect(settings, &SettingsPage::applyRequested, this, [this] {
        if (noCalls) {
            restartPending = true;
            if (!engine.send(SipAction::Stop))
                restart();
        }
    });
    connect(&engine, &QThread::finished, this, [this] {
        registration->setText(tr("SIP 引擎已停止"));
        dialer->setCapabilities(false, false);
        if (restartPending)
            restart();
    });
    connect(&engine, &SipEngine::ready, this, [this](bool audio, bool video) {
        videoAvailable = video;
        settings->load();
        dialer->setCapabilities(audio, video);
        callsPage->setVideoAvailable(video);
    });
    connect(settings, &SettingsPage::accountsSaved, this, [this](const QString &contents) {
        if (!engine.send(SipAction::UpdateAccounts, {}, contents))
            settings->setAccountUpdate(tr("已保存账号。SIP 引擎未运行，请重启客户端以应用。"));
    });
    connect(&engine, &SipEngine::accountUpdate, settings, &SettingsPage::setAccountUpdate);
    connect(&engine, &SipEngine::deviceCatalogReady, settings, &SettingsPage::setDeviceCatalog);
    connect(settings, &SettingsPage::scanDevicesRequested, this, [this] {
        if (!engine.send(SipAction::ScanDevices))
            settings->setAccountUpdate(tr("SIP 引擎未运行，暂时无法扫描设备。"));
    });
    connect(&engine, &SipEngine::videoStatus, dialer, &DialerPage::setVideoStatus);
    connect(&engine, &SipEngine::modulesLoaded, settings, &SettingsPage::setModules);
    connect(&engine, &SipEngine::restartRejected, this, [this] { restartPending = false; });
    connect(&engine, &SipEngine::snapshot, this, [this](const auto &accounts, const auto &calls) {
        const bool lastCallEnded = !noCalls && calls.isEmpty();
        noCalls = calls.isEmpty();
        dialer->setAccounts(accounts);
        settings->setAccounts(accounts);
        settings->setIdle(noCalls);
        callsPage->setCalls(calls);
        updateIncomingDialogs(calls);
        if (lastCallEnded && pages->currentWidget() == callsPage) {
            navigation->button(pages->indexOf(dialer))->setChecked(true);
            pages->setCurrentWidget(dialer);
        }
        for (const auto &call : calls) {
            if (call.established && !establishedCalls.contains(call.id)) {
                establishedCalls.insert(call.id);
                if (!exiting && settings->recordingOptions().automatic && !recorders.contains(call.id))
                    startRecording(call, true);
            }
        }
    });
    connect(&engine, &SipEngine::ended, this, [this](const SipCall &call) {
        establishedCalls.remove(call.id);
        const auto historyId = history.record(call, savedRecordings.take(call.id));
        if (auto *recorder = recorders.value(call.id))
            recordingHistoryIds.insert(recorder, historyId);
        stopRecording(call.id);
        callsPage->forgetCall(call.id);
        dialer->setHistory(history.entries());
    });
    connect(dialer, &DialerPage::historyRemovalRequested, this, [this](const QString &id) {
        history.remove(id);
        dialer->setHistory(history.entries());
    });
    connect(dialer, &DialerPage::accountStatusChanged, this, [this](const QString &status, bool registered) {
        registration->setText(status);
        setConnected(registration, registered);
    });
    connect(dialer, &DialerPage::dialRequested, this, [this](const QString &account, const QString &address, bool video) {
        if (engine.send(SipAction::Dial, account, address, video))
            openCalls();
    });
    connect(callsPage, &CallPage::newCall, this, &MainWindow::openCalls);
    connect(callsPage, &CallPage::recordingRequested, this, &MainWindow::toggleRecording);
    connect(&engine, &QThread::finished, this, [this] { stopRecordings(); });
    connect(callsPage, &CallPage::actionRequested, this,
            [this](SipAction action, const QString &id, const QString &value, bool flag) {
        if (!engine.send(action, id, value, flag))
            statusBar()->showMessage(tr("SIP 引擎不可用。"), 5000);
    });
    connect(&engine, &SipEngine::problem, this, [this](const QString &message) {
        statusBar()->showMessage(message, 10000);
    });

    auto *frameTimer = new QTimer(this);
    frameTimer->setInterval(33);
    frameTimer->setTimerType(Qt::PreciseTimer);
    connect(frameTimer, &QTimer::timeout, this, [this] {
        const auto stream = callsPage->videoStream();
        if (pages->currentWidget() == callsPage && stream)
            callsPage->showFrames(engine.framesFor(stream));
        for (auto *recorder : recorders.values()) {
            if (recorder->videoStream())
                recorder->sample(engine.framesFor(recorder->videoStream()));
        }
    });
    frameTimer->start();
    dialer->setHistory(history.entries());
    engine.start();
}

void MainWindow::toggleRecording(const SipCall &call)
{
    if (recorders.contains(call.id))
        stopRecording(call.id);
    else
        startRecording(call, false);
}

void MainWindow::startRecording(const SipCall &call, bool automatic)
{
    if (!call.established || !call.audio || recorders.contains(call.id))
        return;
    const auto options = settings->recordingOptions();
    const QDir directory(options.directory);
    if (!directory.exists() && !QDir().mkpath(directory.absolutePath())) {
        statusBar()->showMessage(tr("无法创建录制目录：%1").arg(directory.absolutePath()), 10000);
        return;
    }
    const QString extension = call.video ? ".mp4" : ".wav";
    const auto time = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss-zzz");
    const auto suffix = QUuid::createUuid().toString(QUuid::Id128).left(6);
    const auto local = recordingParty(call.localAddress);
    const auto remote = recordingParty(call.address);
    const auto caller = call.outgoing ? local : remote;
    const auto callee = call.outgoing ? remote : local;
    const auto name = tr("主叫-%1_被叫-%2_%3-%4%5")
        .arg(caller.isEmpty() ? tr("未知") : caller, callee.isEmpty() ? tr("未知") : callee,
             time, suffix, extension);
    QString path = directory.absoluteFilePath(name);
    SipCall current = call;
    if (!automatic) {
        path = QFileDialog::getSaveFileName(this, tr("保存通话录制"), path,
            call.video ? tr("MP4 视频 (*.mp4)") : tr("WAV 音频 (*.wav)"));
        if (path.isEmpty())
            return;
        if (!path.endsWith(extension, Qt::CaseInsensitive))
            path += extension;
        current = callsPage->activeCall();
        if (current.id != call.id || !current.established || bool(current.video) != bool(call.video)
            || recorders.contains(call.id)) {
            statusBar()->showMessage(tr("通话状态已变化，请重新选择录制。"), 8000);
            return;
        }
    }
    auto *recorder = new CallRecorder(this);
    const auto error = recorder->start(current.video, current.audio, path, options.stereo);
    if (!error.isEmpty()) {
        recorder->deleteLater();
        statusBar()->showMessage(error, 10000);
        return;
    }
    const QString id = current.id;
    recorders.insert(id, recorder);
    connect(recorder, &CallRecorder::finished, this, [this, id, recorder](const QString &message, const QString &savedPath) {
        const auto historyId = recordingHistoryIds.take(recorder);
        if (!savedPath.isEmpty()) {
            if (!historyId.isEmpty()) {
                if (history.addRecording(historyId, savedPath))
                    dialer->setHistory(history.entries());
            } else if (establishedCalls.contains(id)) {
                savedRecordings[id].append(savedPath);
            }
        }
        recorders.remove(id);
        recorder->deleteLater();
        callsPage->setRecording(id, false, false);
        statusBar()->showMessage(message, 20000);
        if (exiting && recorders.isEmpty())
            QCoreApplication::quit();
    });
    callsPage->setRecording(id, true, false);
    if (current.video)
        recorder->sample(engine.framesFor(current.video));
}

void MainWindow::stopRecording(const QString &id)
{
    auto *recorder = recorders.value(id);
    if (!recorder || !recorder->active())
        return;
    callsPage->setRecording(id, false, true);
    recorder->stop();
}

void MainWindow::stopRecordings()
{
    for (const auto &id : recorders.keys())
        stopRecording(id);
}

void MainWindow::updateIncomingDialogs(const QVector<SipCall> &calls)
{
    QSet<QString> ringing;
    for (const auto &call : calls) {
        if (!call.promptIncoming)
            continue;
        ringing.insert(call.id);
        if (!incomingDialogs.contains(call.id))
            incomingDialogs.insert(call.id, showIncomingDialog(call));
    }
    for (auto entry = incomingDialogs.begin(); entry != incomingDialogs.end();) {
        if (ringing.contains(entry.key())) {
            ++entry;
            continue;
        }
        entry.value()->hide();
        entry.value()->deleteLater();
        entry = incomingDialogs.erase(entry);
    }
}

QDialog *MainWindow::showIncomingDialog(const SipCall &call)
{
    auto *dialog = new QDialog(this, Qt::Dialog | Qt::WindowStaysOnTopHint);
    dialog->setWindowTitle(tr("来电"));
    dialog->setMinimumWidth(340);
    auto *layout = new QVBoxLayout(dialog);
    auto *caller = title(call.name.isEmpty() ? call.address : call.name, "heading");
    caller->setTextFormat(Qt::PlainText);
    caller->setWordWrap(true);
    layout->addWidget(caller);
    if (!call.name.isEmpty() && call.name != call.address) {
        auto *address = new QLabel(call.address);
        address->setTextFormat(Qt::PlainText);
        address->setWordWrap(true);
        layout->addWidget(address);
    }
    auto *buttons = new QDialogButtonBox;
    layout->addWidget(buttons);
    auto *accept = buttons->addButton(tr("接听"), QDialogButtonBox::AcceptRole);
    accept->setDefault(true);
    auto *decline = buttons->addButton(tr("拒接"), QDialogButtonBox::RejectRole);
    decline->setProperty("danger", true);
    auto bind = [this, dialog, id = call.id](QPushButton *button, SipAction action, bool flag) {
        connect(button, &QPushButton::clicked, dialog, [this, id, action, flag] {
            if (!engine.send(action, id, {}, flag)) {
                statusBar()->showMessage(tr("SIP 引擎不可用。"), 5000);
                return;
            }
            if (action == SipAction::Answer) {
                callsPage->selectCall(id);
                tray.showWindow();
                openCalls();
            }
        });
    };
    bind(accept, SipAction::Answer, false);
    if (videoAvailable && call.offeredVideo)
        bind(buttons->addButton(tr("视频接听"), QDialogButtonBox::ActionRole), SipAction::Answer, true);
    bind(decline, SipAction::Hangup, true);
    tray.notifyIncoming(call.name.isEmpty() ? call.address : call.name);
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
    return dialog;
}

void MainWindow::restart()
{
    if (QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                QCoreApplication::arguments().mid(1))) {
        quit();
    } else {
        statusBar()->showMessage(tr("无法重启 BareForQt。"), 10000);
    }
}

void MainWindow::openCalls()
{
    navigation->button(1)->setChecked(true);
    pages->setCurrentIndex(1);
}


void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!exiting && tray.available()) {
        hide();
        event->ignore();
        return;
    }
    if (!recorders.isEmpty()) {
        event->ignore();
        quit();
        return;
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::quit()
{
    exiting = true;
    if (!recorders.isEmpty()) {
        stopRecordings();
        return;
    }
    QCoreApplication::quit();
}
