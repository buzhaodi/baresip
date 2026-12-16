#include "calls.h"
#include "engine.h"
#include "audiogain.h"
#include <QRegularExpression>

extern "C" {
#include <re.h>
#include <baresip.h>
}

namespace {
QString fromSip(const char *value)
{
    return QString::fromUtf8(value ? value : "");
}

// Strip URI credentials and headers before publishing data to Qt or history.
QString publicUri(QString value)
{
    static const QRegularExpression credentials(R"(^(sips?:[^:@;]+):[^@]*@)",
                                                 QRegularExpression::CaseInsensitiveOption);
    value.replace(credentials, QStringLiteral("\\1@"));
    return value.section(u'?', 0, 0);
}

QString addressOf(struct ua *agent)
{
    return fromSip(account_aor(ua_account(agent)));
}

QStringList outputDevices()
{
    QStringList devices;
    for (auto *item = list_head(baresip_auplayl()); item; item = item->next) {
        const auto *driver = static_cast<const struct auplay *>(item->data);
        const QString name = fromSip(driver->name);
        if (list_isempty(&driver->dev_list))
            devices.append(name + ",default");
        for (auto *entry = list_head(&driver->dev_list); entry; entry = entry->next)
            devices.append(name + "," + fromSip(static_cast<const struct mediadev *>(entry->data)->name));
    }
    return devices;
}

} // namespace

SipCall describeCall(struct call *call)
{
    SipCall result;
    result.id = fromSip(call_id(call));
    result.audio = reinterpret_cast<quintptr>(call_audio(call));
    result.address = publicUri(fromSip(call_peeruri(call)));
    result.localAddress = publicUri(fromSip(call_localuri(call)));
    result.name = fromSip(call_peername(call));
    switch (call_state(call)) {
    case CALL_STATE_INCOMING: result.status = QObject::tr("来电"); break;
    case CALL_STATE_OUTGOING: result.status = QObject::tr("呼叫中"); break;
    case CALL_STATE_RINGING: result.status = QObject::tr("对方振铃"); break;
    case CALL_STATE_EARLY: result.status = QObject::tr("正在建立通话"); break;
    case CALL_STATE_ESTABLISHED: result.status = QObject::tr("已接通"); break;
    case CALL_STATE_TRANSFER: result.status = QObject::tr("正在转接"); break;
    default: result.status = QObject::tr("等待连接"); break;
    }
    result.seconds = call_duration(call);
    result.incoming = call_state(call) == CALL_STATE_INCOMING;
    result.promptIncoming = result.incoming && account_answermode(call_account(call)) != ANSWERMODE_AUTO;
    const bool hasVideo = call_has_video(call);
    result.offeredVideo = result.incoming && hasVideo;
    result.videoCall = hasVideo
        && sdp_media_dir(stream_sdpmedia(video_strm(call_video(call)))) != SDP_INACTIVE;
    result.established = call_state(call) == CALL_STATE_ESTABLISHED;
    result.outgoing = call_is_outgoing(call);
    result.held = call_is_onhold(call);
    if (const auto *codec = audio_codec(call_audio(call), false))
        result.codec = fromSip(codec->name);
    if (auto *video = call_video(call)) {
        const auto *codec = video_codec(video, false);
        if (!codec)
            codec = video_codec(video, true);
        if (codec || hasVideo)
            result.video = reinterpret_cast<quintptr>(video);
        if (codec)
            result.videoCodec = fromSip(codec->name);
    }
    return result;
}

void SipEngine::execute(const Request &request)
{
    if (request.action == SipAction::ScanDevices) {
        emit deviceCatalogReady(collectDevices());
        return;
    }
    if (request.action == SipAction::UpdateAccounts) {
        pendingAccounts = QString::fromUtf8(request.value).split(u'\n');
        accountUpdateDeferred = false;
        applyAccountChanges();
        publish();
        return;
    }
    if (request.action == SipAction::Stop) {
        for (auto *item = list_head(uag_list()); item; item = item->next) {
            if (!list_isempty(ua_calls(static_cast<struct ua *>(item->data)))) {
                emit restartRejected();
                emit problem(tr("正在通话，请挂断后再重启。"));
                return;
            }
        }
        re_cancel();
        return;
    }

    int error = 0;
    struct pl destination;
    pl_set_str(&destination, request.value.constData());
    auto *call = uag_call_find(request.id.constData());
    auto *agent = call ? call_get_ua(call) : nullptr;
    const auto callId = QString::fromUtf8(request.id);
    if (request.action == SipAction::Dial) {
        agent = uag_find_aor(request.id.constData());
        if (!agent) {
            emit problem(tr("请先选择 SIP 账号。"));
            return;
        }
        char *target = nullptr;
        error = account_uri_complete_strdup(ua_account(agent), &target, &destination);
        if (!error)
            error = ua_connect_dir(agent, nullptr, nullptr, target, request.flag ? VIDMODE_ON : VIDMODE_OFF,
                                   SDP_SENDRECV, sendVideo ? SDP_SENDRECV : SDP_RECVONLY);
        if (error) {
            SipCall failed;
            failed.address = publicUri(target ? fromSip(target) : QString::fromUtf8(request.value));
            failed.outgoing = true;
            failed.videoCall = request.flag;
            failed.outcome = CallOutcome::OutgoingFailed;
            emit ended(failed);
        }
        mem_deref(target);
    } else if (!call) {
        if (request.action == SipAction::Digit && request.value.isEmpty())
            return;
        emit problem(tr("此通话已结束。"));
        return;
    } else {
        switch (request.action) {
        case SipAction::Answer:
            if (call_state(call) != CALL_STATE_INCOMING || answeredIncoming.contains(callId))
                return;
            if (request.flag && !sendVideo && call_video(call))
                call_set_video_ldir(call, SDP_RECVONLY);
            error = ua_hold_answer(agent, call, request.flag ? VIDMODE_ON : VIDMODE_OFF);
            if (!error && closedCall != callId)
                answeredIncoming.insert(callId);
            break;
        case SipAction::Hangup:
            if (request.flag && (call_state(call) != CALL_STATE_INCOMING || answeredIncoming.contains(callId)))
                return;
            if (!call_is_outgoing(call) && !answeredIncoming.contains(callId)
                && (call_state(call) == CALL_STATE_INCOMING || call_state(call) == CALL_STATE_EARLY))
                rejectedIncoming.insert(callId);
            ua_hangup(agent, call, call_state(call) == CALL_STATE_INCOMING ? 486 : 0, nullptr);
            break;
        case SipAction::Mute:
            audio_mute(call_audio(call), request.flag);
            muted.insert(QString::fromUtf8(request.id), request.flag);
            break;
        case SipAction::Hold:
            error = call_hold(call, request.flag);
            break;
        case SipAction::Digit:
            if (request.value.isEmpty()) {
                if (sendingDigits.remove(callId))
                    error = call_send_digit(call, KEYCODE_REL);
            } else if (request.value.size() == 1 && isDtmfDigit(request.value.at(0))
                       && call_state(call) == CALL_STATE_ESTABLISHED && !call_is_onhold(call)
                       && !sendingDigits.contains(callId)) {
                error = call_send_digit(call, request.value.at(0));
                if (!error)
                    sendingDigits.insert(callId);
            }
            break;
        case SipAction::Transfer: {
            char *target = nullptr;
            error = account_uri_complete_strdup(ua_account(agent), &target, &destination);
            if (!error)
                error = call_transfer(call, target);
            mem_deref(target);
            break;
        }
        case SipAction::Gain:
            AudioGain::set(call_audio(call), request.flag, request.value.toInt());
            break;
        case SipAction::Output: {
            const int comma = request.value.indexOf(',');
            if (comma <= 0)
                error = EINVAL;
            else
                error = audio_set_player(call_audio(call), request.value.left(comma).constData(),
                                         request.value.mid(comma + 1).constData());
            break;
        }
        default:
            break;
        }
    }
    if (error)
        emit problem(tr("SIP 操作失败（错误 %1）。").arg(error));
    publish();
}

void SipEngine::publish()
{
    QVector<SipAccount> accounts;
    QVector<SipCall> calls;
    for (auto *item = list_head(uag_list()); item; item = item->next) {
        auto *agent = static_cast<struct ua *>(item->data);
        auto *account = ua_account(agent);
        QString status = tr("注册中");
        if (!account_regint(account))
            status = tr("直连 SIP（未启用注册）");
        else if (ua_isregistered(agent))
            status = tr("已注册");
        else if (ua_regfailed(agent))
            status = tr("注册失败");
        accounts.append({addressOf(agent), fromSip(account_display_name(account)), status});
        for (auto *entry = list_head(ua_calls(agent)); entry; entry = entry->next) {
            auto call = describeCall(static_cast<struct call *>(entry->data));
            if (call.id.isEmpty() || call.id == closedCall)
                continue;
            if (call.established && call.videoCall)
                connectedVideoCalls.insert(call.id);
            if (call.incoming && answeredIncoming.contains(call.id)) {
                call.incoming = call.promptIncoming = false;
                call.status = tr("正在建立通话");
            }
            call.muted = muted.value(call.id);
            {
                QMutexLocker lock(&receivedDigitsMutex);
                call.receivedDigits = receivedDigits.value(call.id);
            }
            const auto levels = AudioGain::levels(call_audio(static_cast<struct call *>(entry->data)));
            call.micGain = levels.microphone;
            call.speakerGain = levels.speaker;
            call.outputs = outputDevices();
            calls.append(call);
        }
    }
    updateRinging(calls);
    emit snapshot(accounts, calls);
}

void SipEngine::closeCall(struct call *call, const QString &reason)
{
    if (!call)
        return;
    const auto id = fromSip(call_id(call));
    if (id.isEmpty() || closedCall == id)
        return;
    closedCall = id;
    muted.remove(id);
    {
        QMutexLocker lock(&receivedDigitsMutex);
        receivedDigits.remove(id);
    }
    sendingDigits.remove(id);
    playHangup = handlesCallTones;
    const bool answeredLocally = answeredIncoming.remove(id);
    const bool connected = connectedCalls.remove(id);
    const bool connectedVideo = connectedVideoCalls.remove(id);
    const bool rejectedLocally = rejectedIncoming.remove(id);
    auto entry = describeCall(call);
    const auto code = call_scode(call);
    if (connected || entry.established || entry.seconds)
        entry.outcome = CallOutcome::Answered;
    else if (entry.outgoing)
        entry.outcome = code == 486 || code == 600 || code == 603
            ? CallOutcome::Rejected : CallOutcome::OutgoingFailed;
    else
        entry.outcome = rejectedLocally || (!answeredLocally && reason == QStringLiteral("Rejected by user"))
            ? CallOutcome::Rejected : CallOutcome::Missed;
    if (entry.outcome == CallOutcome::Answered)
        entry.videoCall |= connectedVideo;
    else
        entry.videoCall = entry.outgoing ? call_video(call) != nullptr : call_has_video(call);
    emit ended(entry);
}

void SipEngine::playCallTone(struct play **playback, const char *key, bool ring)
{
    struct pl file = PL_INIT;
    if (conf_get(conf_cur(), key, &file) || !pl_strcmp(&file, "none"))
        return;
    const QByteArray filename(file.p, file.l);
    const auto &audio = conf_config()->audio;
    const bool useAlert = ring && *audio.alert_mod;
    const char *module = useAlert ? audio.alert_mod : audio.play_mod;
    const char *device = useAlert ? audio.alert_dev : audio.play_dev;
    int error = play_file(playback, baresip_player(), filename.constData(), ring ? -1 : 1,
                          module, device);
    if (useAlert && (error || !*playback))
        error = play_file(playback, baresip_player(), filename.constData(), -1,
                          audio.play_mod, audio.play_dev);
    if (error || !*playback)
        emit problem(ring ? tr("无法播放来电铃声，请检查提示音设备和铃声文件。")
                          : tr("无法播放挂机提示音，请检查输出设备和提示音文件。"));
}

void SipEngine::updateRinging(const QVector<SipCall> &calls)
{
    if (!handlesCallTones)
        return;
    bool incoming = false;
    bool established = false;
    for (const auto &call : calls) {
        incoming |= call.promptIncoming;
        established |= call.established;
    }
    const bool shouldRing = incoming && !established;
    if (ringing != shouldRing) {
        ringing = shouldRing;
        if (ringing) {
            hangupPlayback = static_cast<struct play *>(mem_deref(hangupPlayback));
            playCallTone(&ringPlayback, "ring_aufile", true);
        } else {
            ringPlayback = static_cast<struct play *>(mem_deref(ringPlayback));
        }
    }
    if (playHangup && !ringing && !established) {
        hangupPlayback = static_cast<struct play *>(mem_deref(hangupPlayback));
        playCallTone(&hangupPlayback, "hangup_aufile", false);
    }
    playHangup = false;
}
