#include "callpage.h"
#include "callcontrols.h"
#include "videoview.h"
#include "widgets.h"

#include <QtWidgets>

namespace {
QString timerText(unsigned seconds)
{
    return QStringLiteral("%1:%2").arg(seconds / 60, 2, 10, QLatin1Char('0'))
                                  .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}
} // namespace

CallPage::CallPage()
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(20, 12, 20, 12);
    layout->setSpacing(16);
    auto *session = card(layout, 7);
    auto *details = card(layout, 3);
    callHeading = title(tr("通话"), "heading");
    session->addWidget(callHeading);
    picture = new VideoView;
    session->addWidget(picture, 1);
    session->addStretch();
    avatar = title("?", "avatar");
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(88, 88);
    session->addWidget(avatar, 0, Qt::AlignHCenter);
    caller = title(tr("暂无通话"), "heading");
    caller->setAlignment(Qt::AlignCenter);
    caller->setWordWrap(true);
    session->addWidget(caller);
    state = title({}, "badge");
    session->addWidget(state, 0, Qt::AlignHCenter);
    session->addStretch();
    auto *levels = new QFormLayout;
    mic = new QSlider(Qt::Horizontal);
    speaker = new QSlider(Qt::Horizontal);
    for (auto *slider : {mic, speaker}) {
        slider->setRange(0, 100);
        slider->setValue(100);
    }
    levels->addRow(tr("麦克风"), mic);
    levels->addRow(tr("扬声器"), speaker);
    session->addLayout(levels);
    connect(mic, &QSlider::valueChanged, this, [this](int value) {
        send(SipAction::Gain, QString::number(value), true);
    });
    connect(speaker, &QSlider::valueChanged, this, [this](int value) {
        send(SipAction::Gain, QString::number(value), false);
    });

    controls = new CallControls;
    session->addWidget(controls);
    connect(controls, &CallControls::actionRequested, this, &CallPage::actionRequested);

    details->addWidget(title(tr("通话详情")));
    callList = new QListWidget;
    callList->setMaximumHeight(172);
    details->addWidget(callList);
    addressLabel = title({}, "");
    addressLabel->setWordWrap(true);
    codecLabel = title({}, "");
    codecLabel->setWordWrap(true);
    details->addWidget(addressLabel);
    details->addWidget(codecLabel);
    dtmfLabel = new QLabel;
    dtmfLabel->setWordWrap(true);
    dtmfLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    details->addWidget(dtmfLabel);
    details->addWidget(new QLabel(tr("音频输出设备")));
    output = new QComboBox;
    output->setMinimumContentsLength(14);
    output->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    output->addItem(tr("使用已配置的输出设备"), QString());
    details->addWidget(output);
    recordButton = new QPushButton(tr("录制视频"));
    details->addWidget(recordButton);
    connect(recordButton, &QPushButton::clicked, this, [this] { emit recordingRequested(activeCall()); });
    details->addStretch();
    connect(output, &QComboBox::activated, this, [this](int index) {
        const QString id = output->itemData(index).toString();
        if (!id.isEmpty()) {
            outputChoices[selected] = id;
            send(SipAction::Output, id);
        }
    });
    connect(callList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        selected = item ? item->data(Qt::UserRole).toString() : QString();
        refreshCall();
    });
    refreshCall();
}

SipCall CallPage::activeCall() const
{
    for (const auto &call : currentCalls)
        if (call.id == selected)
            return call;
    return {};
}

void CallPage::send(SipAction action, const QString &value, bool flag)
{
    if (!selected.isEmpty())
        emit actionRequested(action, selected, value, flag);
}

void CallPage::setCalls(const QVector<SipCall> &calls)
{
    bool sameCalls = calls.size() == currentCalls.size();
    for (int i = 0; sameCalls && i < calls.size(); ++i)
        sameCalls = calls.at(i).id == currentCalls.at(i).id;
    if (!sameCalls) {
        for (const auto &call : calls) {
            if (std::none_of(currentCalls.begin(), currentCalls.end(),
                [&call](const SipCall &old) { return old.id == call.id; })) {
                selected = call.id;
                emit newCall();
            }
        }
    }
    currentCalls = calls;
    if (!sameCalls) {
        const QSignalBlocker block(callList);
        callList->clear();
        for (const auto &call : calls) {
            auto *item = new QListWidgetItem(call.name.isEmpty() ? call.address : call.name, callList);
            item->setData(Qt::UserRole, call.id);
            if (call.id == selected)
                callList->setCurrentItem(item);
        }
        if (!callList->currentItem()) {
            if (calls.isEmpty())
                selected.clear();
            else {
                selected = calls.first().id;
                callList->setCurrentRow(0);
            }
        }
    }
    refreshCall();
}

void CallPage::selectCall(const QString &id)
{
    for (int row = 0; row < callList->count(); ++row) {
        auto *item = callList->item(row);
        if (item->data(Qt::UserRole).toString() == id) {
            callList->setCurrentItem(item);
            return;
        }
    }
}

void CallPage::setVideoAvailable(bool available)
{
    videoAvailable = available;
    refreshCall();
}

void CallPage::forgetCall(const QString &id)
{
    outputChoices.remove(id);
}

quintptr CallPage::videoStream() const
{
    return picture->stream();
}

void CallPage::showFrames(const VideoFrames &frames)
{
    picture->showFrames(frames);
}

void CallPage::setRecording(const QString &id, bool active, bool saving)
{
    if (active)
        recordingCalls.insert(id);
    else
        recordingCalls.remove(id);
    if (saving)
        savingCalls.insert(id);
    else
        savingCalls.remove(id);
    refreshCall();
}

void CallPage::refreshCall()
{
    const auto call = activeCall();
    const bool active = !call.id.isEmpty();
    const bool video = call.video != 0;
    picture->showStream(call.video);
    const bool recording = recordingCalls.contains(call.id);
    const bool saving = savingCalls.contains(call.id);
    recordButton->setVisible(call.established || recording || saving);
    recordButton->setEnabled(recording || (!saving && call.established));
    recordButton->setText(recording ? tr("停止录制") :
                          saving ? tr("正在保存录制…") : video ? tr("录制视频") : tr("录制音频"));
    callHeading->setText(!active ? tr("通话") : video ? tr("视频通话") : tr("语音通话"));
    avatar->setVisible(active && !video);
    const auto name = call.name.isEmpty() ? call.address : call.name;
    const auto words = name.split(u' ', Qt::SkipEmptyParts);
    avatar->setText(words.size() > 1 ? words.first().left(1) + words.last().left(1) : name.left(2).toUpper());
    caller->setText(active ? name : tr("暂无通话"));
    state->setVisible(active);
    setConnected(state, call.established && !call.held);
    state->setText(call.held ? tr("保持中") : call.established ? tr("已接通  ·  %1").arg(timerText(call.seconds))
                                                            : call.status);
    addressLabel->setText(active ? tr("SIP 地址\n%1").arg(call.address) : tr("请选择通话。"));
    codecLabel->setText(active ? tr("音频编码：%1").arg(call.codec.isEmpty() ? tr("未协商") : call.codec)
                   + (video ? tr("\n视频编码：%1").arg(call.videoCodec) : QString()) : QString());
    dtmfLabel->setVisible(active && !call.receivedDigits.isEmpty());
    dtmfLabel->setText(tr("已接收 DTMF：%1").arg(call.receivedDigits));
    controls->setCall(call, videoAvailable);
    mic->setEnabled(call.established && call.micGain >= 0);
    speaker->setEnabled(call.established && call.speakerGain >= 0);
    const QSignalBlocker blockMic(mic), blockSpeaker(speaker);
    mic->setValue(qMax(0, call.micGain));
    speaker->setValue(qMax(0, call.speakerGain));
    const QStringList options = call.outputs;
    if (options != lastOutputs) {
        lastOutputs = options;
        output->clear();
        output->addItem(tr("使用已配置的输出设备"), QString());
        for (const QString &option : options)
            output->addItem(option, option);
    }
    output->setCurrentIndex(qMax(0, output->findData(outputChoices.value(selected))));
    output->setEnabled(call.established && output->count() > 1);
}
