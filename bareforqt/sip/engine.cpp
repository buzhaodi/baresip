#include "engine.h"
#include "calls.h"
#include "audiogain.h"
#include "runtimeconfig.h"
#include "videodevices.h"

#include <QDir>
#include <QFile>
#include <memory>

extern "C" {
#include <re.h>
#define DEBUG_MODULE "bareforqt"
#define DEBUG_LEVEL 0
#include <re_dbg.h>
#include <baresip.h>
}

SipEngine::SipEngine(QString path) : directory(std::move(path)) {}

SipEngine::~SipEngine()
{
    shutdown();
}

bool SipEngine::send(SipAction action, const QString &id, const QString &value, bool flag)
{
    QMutexLocker lock(&queueMutex);
    if (!queue || stopping)
        return false;
    auto request = std::make_unique<Request>(Request{action, id.toUtf8(), value.toUtf8(), flag});
    if (mqueue_push(queue, 0, request.get()))
        return false;
    pending.insert(request.release());
    return true;
}

void SipEngine::shutdown()
{
    {
        QMutexLocker lock(&queueMutex);
        stopping = true;
        if (queue)
            mqueue_push(queue, 1, nullptr);
    }
    wait();
}

VideoFrames SipEngine::framesFor(quintptr stream)
{
    return videoDisplay.framesFor(stream);
}

void SipEngine::receive(int code, void *data, void *context)
{
    auto *engine = static_cast<SipEngine *>(context);
    if (code == 1) {
        re_cancel();
        return;
    }
    const std::unique_ptr<Request> request(static_cast<Request *>(data));
    {
        QMutexLocker lock(&engine->queueMutex);
        engine->pending.remove(request.get());
    }
    engine->execute(*request);
}
void SipEngine::tick(void *context)
{
    auto *engine = static_cast<SipEngine *>(context);
    engine->applyAccountChanges();
    engine->publish();
    QStringList loaded;
    for (auto *entry = list_head(mod_list()); entry; entry = entry->next) {
        const auto *module = mod_export(static_cast<struct mod *>(entry->data));
        loaded.append(QString::fromUtf8(module->name));
    }
    if (loaded != engine->publishedModules) {
        engine->publishedModules = loaded;
        emit engine->modulesLoaded(loaded);
    }
    tmr_start(engine->snapshotTimer, 500, tick, context);
}

void SipEngine::run()
{
    bool filterRegistered = false;
    struct tmr timer;
    struct mqueue *events = nullptr;
    bool core = false, userAgents = false, workers = false;
    int error = libre_init();
    if (error) {
        emit problem(tr("无法初始化 libre（错误 %1）。").arg(error));
        return;
    }
    tmr_init(&timer);
    dbg_init(DBG_WARNING, DBG_NONE);
    log_enable_stdout(false);
    const QByteArray path = QFile::encodeName(directory);
    error = conf_path_set(path.constData());
    if (!error) {
        QFile file(QDir(directory).filePath("config"));
        if (!file.exists()) {
            const auto defaults = *conf_config();
            error = conf_configure();
            *conf_config() = defaults;
            dbg_init(DBG_WARNING, DBG_NONE);
        }
        if (!error && !file.open(QIODevice::ReadOnly))
            error = EACCES;
        if (!error) {
            const auto bytes = runtimeConfig(file.readAll());
            error = conf_configure_buf(reinterpret_cast<const uint8_t *>(bytes.constData()), bytes.size());
        }
    }
    if (!error) {
        error = re_thread_async_init(4);
        workers = !error;
    }
    if (!error) {
        error = baresip_init(conf_config());
        core = !error;
    }
    if (!error) {
        if (*conf_config()->audio.audio_path)
            play_set_path(baresip_player(), conf_config()->audio.audio_path);
        error = ua_init("BareForQt", true, true, true);
        userAgents = !error;
    }
    const auto onEvent = [](enum bevent_ev event, struct bevent *data, void *arg) {
        auto *self = static_cast<SipEngine *>(arg);
        if (event == BEVENT_VU_RX || event == BEVENT_VU_TX || event == BEVENT_CALL_RTCP)
            return;
        if (event == BEVENT_CALL_DTMF_START) {
            auto *call = bevent_get_call(data);
            const QByteArray digit(bevent_get_text(data));
            if (!call || digit.size() != 1 || !isDtmfDigit(digit.at(0)))
                return;
            const QString id = QString::fromUtf8(call_id(call));
            if (id.isEmpty())
                return;
            QMutexLocker lock(&self->receivedDigitsMutex);
            auto &sequence = self->receivedDigits[id];
            sequence = (sequence + QLatin1Char(digit.at(0))).right(64);
            return;
        }
        if (event == BEVENT_CALL_TRANSFER_FAILED)
            emit self->problem(self->tr("对端拒绝了转接。"));
        if (event == BEVENT_AUDIO_ERROR)
            emit self->problem(self->tr("音频设备发生错误。"));
        if (event == BEVENT_CALL_ESTABLISHED) {
            if (auto *call = bevent_get_call(data)) {
                const auto id = QString::fromUtf8(call_id(call));
                self->connectedCalls.insert(id);
                if (describeCall(call).videoCall)
                    self->connectedVideoCalls.insert(id);
            }
        }
        if (event == BEVENT_CALL_CLOSED)
            self->closeCall(bevent_get_call(data), QString::fromUtf8(bevent_get_text(data)));
        if (event == BEVENT_CALL_INCOMING && !mod_find("menu.so") && !mod_find("menu")) {
            auto *call = bevent_get_call(data);
            if (call && account_answermode(call_account(call)) == ANSWERMODE_AUTO)
                call_start_answtmr(call, 0);
        }
        // Registration and call lists are sampled after the core completes
        // the current event, including removal of a closed call.
        tmr_start(self->snapshotTimer, 0, tick, self);
    };
    snapshotTimer = &timer;
    if (!error)
        error = bevent_register(onEvent, this);
    if (!error)
        error = videoDisplay.start();
    if (!error) {
        uag_set_exit_handler([](void *) { re_cancel(); }, nullptr);
        error = conf_modules();
        if (!error) {
            handlesCallTones = !mod_find("menu.so") && !mod_find("menu");
            if (handlesCallTones)
                conf_config()->call.accept = true;
            const auto video = configureVideoDevices();
            sendVideo = video.canSend;
            emit videoStatus(video.description);
            QFile accountsFile(QDir(directory).filePath("accounts"));
            if (accountsFile.open(QIODevice::ReadOnly))
                runtimeAccounts = QString::fromUtf8(accountsFile.readAll()).split(u'\n');
            AudioGain::start();
            filterRegistered = true;
        }
    }
    if (!error)
        error = mqueue_alloc(&events, receive, this);
    if (!error) {
        bool runLoop;
        {
            QMutexLocker lock(&queueMutex);
            runLoop = !stopping;
            if (runLoop)
                queue = events;
        }
        if (runLoop) {
            emit deviceCatalogReady(collectDevices());
            emit ready(list_count(baresip_aucodecl()),
                       list_count(baresip_vidcodecl()));
            tick(this);
            error = re_main(nullptr);
        }
    }
    {
        QMutexLocker lock(&queueMutex);
        queue = nullptr;
        qDeleteAll(pending);
        pending.clear();
    }
    mem_deref(events);
    bevent_unregister(onEvent);
    ringPlayback = static_cast<struct play *>(mem_deref(ringPlayback));
    hangupPlayback = static_cast<struct play *>(mem_deref(hangupPlayback));
    ringing = playHangup = false;
    sendingDigits.clear();
    connectedCalls.clear();
    connectedVideoCalls.clear();
    rejectedIncoming.clear();
    answeredIncoming.clear();
    tmr_cancel(&timer);
    if (userAgents) {
        ua_stop_all(true);
        ua_close();
    }
    receivedDigits.clear();
    if (filterRegistered)
        AudioGain::stop();
    videoDisplay.stop();
    if (core) {
        module_app_unload();
        baresip_close();
    }
    conf_close();
    mod_close();
    if (!publishedModules.isEmpty()) {
        publishedModules.clear();
        emit modulesLoaded(publishedModules);
    }
    if (workers)
        re_thread_async_close();
    libre_close();
    if (error)
        emit problem(tr("无法运行 SIP 引擎（错误 %1）。请检查配置目录。").arg(error));
}
