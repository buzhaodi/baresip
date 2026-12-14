#include "dialerpage.h"
#include "widgets.h"

#include <QtWidgets>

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
    refreshDialButtons();

    historyPanel->addWidget(title(tr("最近通话")));
    recent = new QListWidget;
    historyPanel->addWidget(recent, 1);
    auto *bottom = new QHBoxLayout;
    bottom->addStretch();
    auto *redial = button(tr("回拨"), bottom);
    redial->setEnabled(false);
    historyPanel->addLayout(bottom);
    connect(recent, &QListWidget::currentItemChanged, redial, [redial](QListWidgetItem *item) {
        redial->setEnabled(item && !item->data(Qt::UserRole).toString().isEmpty());
    });
    auto callback = [this] {
        if (auto *item = recent->currentItem()) {
            target->setText(item->data(Qt::UserRole).toString());
            if (audioDial->isEnabled())
                dial(false);
        }
    };
    connect(redial, &QPushButton::clicked, this, callback);
    connect(recent, &QListWidget::itemDoubleClicked, this, [callback](QListWidgetItem *) { callback(); });
}

void DialerPage::refreshDialButtons()
{
    const bool enabled = !accounts->currentData().toString().isEmpty()
                      && !target->text().trimmed().isEmpty();
    audioDial->setEnabled(enabled && audioAvailable);
    videoDial->setEnabled(enabled && audioAvailable && videoAvailable);
    videoDial->setToolTip(videoStatus);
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

void DialerPage::setHistory(const QVariantList &history)
{
    recent->clear();
    if (history.isEmpty()) {
        auto *empty = new QListWidgetItem(tr("暂无通话记录"), recent);
        empty->setFlags(Qt::NoItemFlags);
    }
    for (const auto &value : history) {
        const auto entry = value.toMap();
        const auto address = entry.value("address").toString();
        auto name = entry.value("name").toString();
        if (name.isEmpty())
            name = address;
        const auto direction = entry.value("outgoing").toBool() ? tr("呼出") : tr("呼入");
        const auto date = entry.value("date").toDateTime().toString("MM-dd HH:mm");
        auto *item = new QListWidgetItem(tr("%1\n%2  ·  %3  ·  %4").arg(name, direction,
                               entry.value("status").toString(), date), recent);
        item->setData(Qt::UserRole, address);
    }
}

void DialerPage::setVideoStatus(const QString &message)
{
    videoStatus = message;
    videoHint->setText(message);
    videoHint->setVisible(!message.isEmpty());
    refreshDialButtons();
}
