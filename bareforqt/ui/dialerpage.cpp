#include "dialerpage.h"
#include "widgets.h"
#include "recordingplayer.h"

#include <QtWidgets>
#include <QPainterPath>

namespace {
QString historyStatus(CallOutcome outcome)
{
    switch (outcome) {
    case CallOutcome::Missed: return QObject::tr("未接");
    case CallOutcome::Rejected: return QObject::tr("拒接");
    case CallOutcome::Answered: return QObject::tr("已接");
    case CallOutcome::OutgoingFailed: return QObject::tr("呼出失败");
    default: return {};
    }
}

class HistoryText : public QLabel {
public:
    explicit HistoryText(const QString &text) : QLabel(text), fullText(text)
    {
        setTextFormat(Qt::PlainText);
        setToolTip(text);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        setText(fontMetrics().elidedText(fullText, Qt::ElideRight, contentsRect().width()));
    }

private:
    QString fullText;
};

QPixmap historyIcon(CallOutcome outcome, bool outgoing, qreal pixelRatio)
{
    QPixmap icon(QSize(32, 32) * pixelRatio);
    icon.setDevicePixelRatio(pixelRatio);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    QColor foreground("#19428e");
    QColor background("#e3eeff");
    if (outcome == CallOutcome::Answered) {
        foreground = QColor("#00693a");
        background = QColor("#d6f8e5");
    } else if (outcome != CallOutcome::Unknown) {
        foreground = QColor("#a62a43");
        background = QColor("#fce7eb");
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    painter.drawEllipse(QRectF(0, 0, 32, 32));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(foreground, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath handset;
    handset.moveTo(9, 7);
    handset.lineTo(13, 7);
    handset.lineTo(14.5, 12);
    handset.lineTo(12, 14);
    handset.quadTo(14, 18, 18, 20);
    handset.lineTo(20, 17.5);
    handset.lineTo(25, 19);
    handset.lineTo(25, 23);
    handset.quadTo(25, 25, 22, 25);
    handset.quadTo(8, 22, 7, 10);
    handset.quadTo(7, 7, 9, 7);
    painter.drawPath(handset);
    if (outcome == CallOutcome::Rejected || outcome == CallOutcome::OutgoingFailed) {
        painter.drawLine(20, 8, 25, 13);
        painter.drawLine(25, 8, 20, 13);
    } else if (outgoing) {
        painter.drawLine(19, 13, 25, 7);
        painter.drawPolyline(QPolygonF{{20, 7}, {25, 7}, {25, 12}});
    } else {
        painter.drawLine(25, 7, 19, 13);
        painter.drawPolyline(QPolygonF{{19, 8}, {19, 13}, {24, 13}});
    }
    return icon;
}

bool isVideoRecording(const QFileInfo &file)
{
    return file.suffix().compare("mp4", Qt::CaseInsensitive) == 0;
}

QString historyMediaType(const QVariantMap &entry)
{
    if (entry.contains("videoCall"))
        return entry.value("videoCall").toBool() ? QObject::tr("视频通话") : QObject::tr("语音通话");

    bool audio = false;
    for (const auto &path : entry.value("recordings").toStringList()) {
        const QFileInfo file(path);
        if (isVideoRecording(file))
            return QObject::tr("视频通话");
        audio |= file.suffix().compare("wav", Qt::CaseInsensitive) == 0;
    }
    return audio ? QObject::tr("语音通话") : QObject::tr("类型未知");
}

QString recordingLabel(const QString &path)
{
    return isVideoRecording(QFileInfo(path)) ? QObject::tr("播放录像") : QObject::tr("播放录音");
}
} // namespace

DialerPage::DialerPage()
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(20, 12, 20, 12);
    layout->setSpacing(16);
    auto *dialer = card(layout, 5);
    auto *historyPanel = card(layout, 7);
    dialer->addWidget(title(tr("拨号")));
    accounts = new QComboBox;
    accounts->setAccessibleName(tr("SIP 账号"));
    dialer->addWidget(accounts);
    auto *entryLabel = new QLabel(tr("号码或 SIP URI"));
    dialer->addWidget(entryLabel);
    auto *entry = new QHBoxLayout;
    target = new QLineEdit;
    target->setPlaceholderText(tr("输入分机号或 sip:user@example.com"));
    entryLabel->setBuddy(target);
    entry->addWidget(target, 1);
    auto *erase = button(tr("⌫"), entry);
    erase->setAccessibleName(tr("退格"));
    connect(erase, &QPushButton::clicked, target, &QLineEdit::backspace);
    dialer->addLayout(entry);
    auto *keys = new QGridLayout;
    const QString digits = "123456789*0#";
    for (int index = 0; index < digits.size(); ++index) {
        const QString digit(digits.at(index));
        auto *key = new QPushButton(digit);
        key->setProperty("keypad", true);
        key->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        keys->addWidget(key, index / 3, index % 3);
        connect(key, &QPushButton::clicked, target, [this, digit] { target->insert(digit); });
    }
    dialer->addLayout(keys, 1);
    auto *actions = new QHBoxLayout;
    audioDial = button(tr("语音通话"), actions, true);
    videoDial = button(tr("视频通话"), actions);
    dialer->addLayout(actions);
    videoHint = new QLabel;
    videoHint->setWordWrap(true);
    videoHint->hide();
    dialer->addWidget(videoHint);
    connect(audioDial, &QPushButton::clicked, this, [this] { dial(false); });
    connect(videoDial, &QPushButton::clicked, this, [this] { dial(true); });
    connect(target, &QLineEdit::returnPressed, audioDial, &QPushButton::click);
    connect(target, &QLineEdit::textChanged, this, &DialerPage::refreshDialButtons);
    connect(accounts, &QComboBox::currentIndexChanged, this, &DialerPage::refreshDialButtons);
    connect(accounts, &QComboBox::currentIndexChanged, this, &DialerPage::publishAccountStatus);

    historyPanel->addWidget(title(tr("最近通话")));
    auto *filters = new QHBoxLayout;
    historySearch = new QLineEdit;
    historySearch->setPlaceholderText(tr("搜索姓名或号码"));
    historySearch->setAccessibleName(tr("搜索通话记录"));
    historySearch->setClearButtonEnabled(true);
    filters->addWidget(historySearch, 1);
    historyFilter = new QComboBox;
    historyFilter->setAccessibleName(tr("筛选通话状态"));
    historyFilter->addItem(tr("全部状态"));
    for (auto outcome : {CallOutcome::Missed, CallOutcome::Rejected,
                         CallOutcome::Answered, CallOutcome::OutgoingFailed})
        historyFilter->addItem(historyStatus(outcome), static_cast<int>(outcome));
    filters->addWidget(historyFilter);
    historyPanel->addLayout(filters);

    recent = new QListWidget;
    recent->setAccessibleName(tr("最近通话"));
    recent->setWordWrap(true);
    historyPanel->addWidget(recent, 1);
    auto *bottom = new QHBoxLayout;
    bottom->addStretch();
    removeButton = button(tr("删除记录"), bottom);
    historyPanel->addLayout(bottom);

    connect(historySearch, &QLineEdit::textChanged, this, &DialerPage::refreshHistory);
    connect(historyFilter, &QComboBox::currentIndexChanged, this, &DialerPage::refreshHistory);
    connect(recent, &QListWidget::currentItemChanged, this, &DialerPage::refreshHistoryActions);
    connect(recent, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        redial(item->data(Qt::UserRole).toMap().value("address").toString());
    });
    connect(removeButton, &QPushButton::clicked, this, [this] {
        const auto id = selectedEntry().value("id").toString();
        if (!id.isEmpty())
            emit historyRemovalRequested(id);
    });
    refreshDialButtons();
}

void DialerPage::refreshDialButtons()
{
    const bool enabled = !accounts->currentData().toString().isEmpty()
                      && !target->text().trimmed().isEmpty();
    audioDial->setEnabled(enabled && audioAvailable);
    videoDial->setEnabled(enabled && audioAvailable && videoAvailable);
    videoDial->setToolTip(videoStatus);
    refreshHistoryActions();
}

void DialerPage::setAccounts(const QVector<SipAccount> &live)
{
    auto previousAccount = accounts->currentData();
    {
        QSignalBlocker block(accounts);
        bool changed = live.size() != accounts->count();
        for (int i = 0; !changed && i < live.size(); ++i)
            changed = accounts->itemData(i).toString() != live.at(i).address
                   || accounts->itemText(i) != accountText(live.at(i));
        if (changed) {
            accounts->clear();
            for (const auto &account : live)
                accounts->addItem(accountText(account), account.address);
            const int index = accounts->findData(previousAccount);
            accounts->setCurrentIndex(index >= 0 ? index : (live.isEmpty() ? -1 : 0));
        }
    }
    liveAccounts = live;
    publishAccountStatus();
    refreshDialButtons();
}

QString DialerPage::accountText(const SipAccount &account) const
{
    return (account.name.isEmpty() ? account.address : account.name)
         + QStringLiteral("  ·  ") + account.status;
}

void DialerPage::publishAccountStatus()
{
    const int index = accounts->currentIndex();
    const QString status = index < 0 ? tr("暂无 SIP 账号") : liveAccounts.value(index).status;
    emit accountStatusChanged(status, status == tr("已注册"));
}

void DialerPage::setCapabilities(bool audio, bool video)
{
    audioAvailable = audio;
    videoAvailable = video;
    refreshDialButtons();
}

void DialerPage::dial(bool video)
{
    emit dialRequested(accounts->currentData().toString(), target->text().trimmed(), video);
}

void DialerPage::setHistory(const QVariantList &entries)
{
    history = entries;
    refreshHistory();
}

void DialerPage::refreshHistory()
{
    const auto selectedId = selectedEntry().value("id").toString();
    const auto query = historySearch->text().trimmed();
    const auto filter = historyFilter->currentData();
    const QSignalBlocker block(recent);
    redialButtons.clear();
    recent->clear();
    for (const auto &value : history) {
        const auto entry = value.toMap();
        const auto address = entry.value("address").toString();
        const auto name = entry.value("name").toString();
        const auto outcome = entry.value("outcome");
        if ((filter.isValid() && filter != outcome)
            || (!name.contains(query, Qt::CaseInsensitive)
                && !address.contains(query, Qt::CaseInsensitive)))
            continue;

        const bool outgoing = entry.value("outgoing").toBool();
        const auto direction = outgoing ? tr("呼出") : tr("呼入");
        const auto callOutcome = static_cast<CallOutcome>(outcome.toInt());
        auto status = historyStatus(callOutcome);
        if (status.isEmpty())
            status = entry.value("status", tr("状态未知")).toString();
        const auto date = entry.value("date").toDateTime().toString("yyyy-MM-dd HH:mm");
        const auto seconds = entry.value("seconds");
        const auto duration = seconds.isValid()
            ? QStringLiteral("%1:%2:%3").arg(seconds.toUInt() / 3600, 2, 10, QLatin1Char('0'))
                .arg(seconds.toUInt() / 60 % 60, 2, 10, QLatin1Char('0'))
                .arg(seconds.toUInt() % 60, 2, 10, QLatin1Char('0'))
            : QStringLiteral("—");
        const auto party = name.isEmpty() || name == address ? address
            : tr("%1  ·  %2").arg(name, address);
        const auto files = entry.value("recordings").toStringList();
        const auto details = tr("%1  ·  %2  ·  %3").arg(direction, status, duration);
        auto *item = new QListWidgetItem(recent);
        item->setData(Qt::UserRole, entry);
        const auto mediaType = historyMediaType(entry);
        item->setData(Qt::AccessibleTextRole, tr("%1，%2，%3，%4").arg(party, mediaType, details, date));

        auto *row = new QWidget;
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(8, 4, 8, 4);
        auto *icon = new QLabel;
        icon->setPixmap(historyIcon(callOutcome, outgoing, devicePixelRatioF()));
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        rowLayout->addWidget(icon);

        auto *labels = new QVBoxLayout;
        labels->setSpacing(2);
        auto *heading = new QHBoxLayout;
        auto *mediaBadge = new QLabel(mediaType);
        mediaBadge->setObjectName("historyMediaBadge");
        heading->addWidget(mediaBadge);
        heading->addWidget(new HistoryText(party), 1);
        labels->addLayout(heading);
        for (const auto &text : {details, date})
            labels->addWidget(new HistoryText(text));
        rowLayout->addLayout(labels, 1);

        auto *redialButton = button(tr("回拨"), rowLayout);
        redialButton->setProperty("historyAction", true);
        redialButton->setAccessibleName(tr("回拨 %1").arg(party));
        redialButton->setEnabled(!address.isEmpty());
        if (!address.isEmpty())
            redialButtons.append(redialButton);
        connect(redialButton, &QPushButton::clicked, this, [this, address] { redial(address); });
        if (!files.isEmpty()) {
            auto *playButton = button(files.size() == 1 ? recordingLabel(files.first()) : tr("播放录制"), rowLayout);
            playButton->setProperty("historyAction", true);
            playButton->setAccessibleName(tr("%1 · %2").arg(playButton->text(), party));
            connect(playButton, &QPushButton::clicked, this, [this, files, playButton] {
                playRecording(files, playButton);
            });
        }
        item->setSizeHint(QSize(0, row->sizeHint().height()));
        recent->setItemWidget(item, row);
        if (entry.value("id").toString() == selectedId)
            recent->setCurrentItem(item);
    }
    if (recent->count() == 0) {
        auto *empty = new QListWidgetItem(history.isEmpty() ? tr("暂无通话记录")
                                                            : tr("没有匹配的通话记录"), recent);
        empty->setFlags(Qt::NoItemFlags);
    }
    refreshHistoryActions();
}

QVariantMap DialerPage::selectedEntry() const
{
    auto *item = recent->currentItem();
    return item ? item->data(Qt::UserRole).toMap() : QVariantMap{};
}

void DialerPage::refreshHistoryActions()
{
    const bool canDial = audioAvailable && !accounts->currentData().toString().isEmpty();
    for (auto *button : redialButtons)
        button->setEnabled(canDial);
    removeButton->setEnabled(!selectedEntry().value("id").toString().isEmpty());
}

void DialerPage::redial(const QString &address)
{
    if (address.isEmpty() || !audioAvailable || accounts->currentData().toString().isEmpty())
        return;
    target->setText(address);
    dial(false);
}

void DialerPage::playRecording(const QStringList &files, QPushButton *playButton)
{
    if (files.size() == 1) {
        openRecording(files.first());
    } else if (!files.isEmpty()) {
        QMenu menu(this);
        for (const auto &path : files) {
            auto *action = menu.addAction(tr("%1  ·  %2").arg(recordingLabel(path), QFileInfo(path).fileName()));
            connect(action, &QAction::triggered, this, [this, path] { openRecording(path); });
        }
        menu.exec(playButton->mapToGlobal(playButton->rect().bottomLeft()));
    }
}

void DialerPage::openRecording(const QString &path)
{
    const QFileInfo file(path);
    if (!file.isFile() || !file.isReadable()) {
        QMessageBox::warning(this, tr("无法播放"), tr("录制文件不存在或无法读取：%1").arg(path));
        return;
    }
    showRecordingPlayer(this, file.absoluteFilePath(), isVideoRecording(file));
}

void DialerPage::setVideoStatus(const QString &message)
{
    videoStatus = message;
    videoHint->setText(message);
    videoHint->setVisible(!message.isEmpty());
    refreshDialButtons();
}
