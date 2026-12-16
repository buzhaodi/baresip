#include "accountsettings.h"
#include "formfield.h"
#include "settingslabels.h"
#include "config/accountdocument.h"
#include "fields.h"

#include <QtWidgets>

using namespace AccountDocument;

namespace {
void refreshLater(AccountSettings *settings, const std::function<void()> &refresh)
{
    QTimer::singleShot(0, settings, refresh);
}
}

AccountSettings::AccountSettings(QStringList &accounts, int &selectedAccount,
                                 const QVector<SipAccount> &sipAccounts, const DeviceCatalog &catalog,
                                 const std::function<void()> &refresh, QWidget *parent)
    : QWidget(parent)
{
    auto *columns = new QHBoxLayout(this);
    auto *list = new QListWidget;
    list->setMinimumWidth(155);
    auto *accountColumn = new QVBoxLayout;
    accountColumn->addWidget(new QLabel(tr("SIP 账号")));
    accountColumn->addWidget(list, 1);
    auto *add = new QPushButton(tr("添加账号"));
    accountColumn->addWidget(add);
    columns->addLayout(accountColumn, 1);
    int row = -1;
    for (int index = 0; index < accounts.size(); ++index) {
        const auto line = accounts.at(index).trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        const auto parsed = parse(line);
        const auto uri = matchUri(parsed.address);
        const QString displayName = parsed.displayName;
        auto *item = new QListWidgetItem(displayName.isEmpty()
            ? uri.captured(2).section(u':', 0, 0) + "@" + uri.captured(3) : displayName, list);
        item->setData(Qt::UserRole, index);
        if (index == selectedAccount)
            row = list->count() - 1;
    }
    if (row < 0 && list->count()) {
        row = 0;
        selectedAccount = list->item(0)->data(Qt::UserRole).toInt();
    }
    list->setCurrentRow(row);
    connect(list, &QListWidget::currentItemChanged, this, [this, &selectedAccount, refresh](QListWidgetItem *item) {
        if (!item)
            return;
        selectedAccount = item->data(Qt::UserRole).toInt();
        refreshLater(this, refresh);
    });
    connect(add, &QPushButton::clicked, this, [this, &accounts, &selectedAccount, refresh] {
        selectedAccount = qMax(0, accounts.size() - 1);
        accounts.insert(selectedAccount, "<sip:user@example.com>;regint=3600;sipnat=rport");
        refreshLater(this, refresh);
    });

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    columns->addLayout(form, 3);
    if (row < 0) {
        form->addRow(new QLabel(tr("添加 SIP 账号后即可拨号。")));
        return;
    }

    const int index = selectedAccount;
    const QString line = accounts.at(index);
    const auto parsed = parse(line);
    const auto uri = matchUri(parsed.address);
    auto currentParts = [&accounts, index] { return parse(accounts.at(index)); };
    auto editPart = [&accounts, index, currentParts](QString AccountLine::*part, const QString &value) {
        auto parts = currentParts();
        parts.*part = value;
        accounts[index] = parts.serialize();
    };

    form->addRow(new QLabel(tr("SIP 账号详情")));
    auto *registration = new QLabel(tr("尚未应用"));
    registration->setObjectName("registrationState");
    const QString address = uri.captured(1) + ":" + uri.captured(2).section(u':', 0, 0) + "@" + uri.captured(3);
    registration->setProperty("address", address);
    for (const auto &account : sipAccounts)
        if (account.address.section(u';', 0, 0) == address)
            registration->setText(account.status);
    form->addRow(tr("注册状态"), registration);
    formField(form, tr("显示名称"), parsed.displayName, {}, {}, {},
              [editPart](const QString &value) { editPart(&AccountLine::displayName, value); });
    formField(form, tr("SIP 用户名"), uri.captured(2).section(u':', 0, 0), {}, {}, {},
              [currentParts, editPart](const QString &value) {
        const auto current = matchUri(currentParts().address);
        const QString credentials = current.captured(2).contains(u':')
            ? ":" + current.captured(2).section(u':', 1) : QString();
        editPart(&AccountLine::address, current.captured(1) + ":" + value + credentials + "@" + current.captured(3) + current.captured(4));
    });
    formField(form, tr("SIP 服务器"), uri.captured(3), {}, {}, {},
              [currentParts, editPart](const QString &value) {
        const auto current = matchUri(currentParts().address);
        editPart(&AccountLine::address, current.captured(1) + ":" + current.captured(2) + "@" + value + current.captured(4));
    });
    const QString transport = parameterValue(uri.captured(4), "transport");
    formField(form, tr("传输协议"), transport, "enum", "udp,tcp,tls,ws,wss", {},
              [currentParts, editPart](const QString &value) {
        editPart(&AccountLine::address, setParameter(currentParts().address, "transport", value));
    });
    const auto initialParts = currentParts();
    const QString tail = initialParts.parameters;
    auto *registerAccount = new QCheckBox(tr("保存后注册到 SIP 服务器"));
    const QString interval = parameterValue(tail, "regint");
    registerAccount->setChecked(interval != "0");
    form->addRow(tr("启用注册"), registerAccount);
    connect(registerAccount, &QCheckBox::toggled, this, [currentParts, editPart](bool enabled) {
        editPart(&AccountLine::parameters, setParameter(currentParts().parameters, "regint",
                                                        enabled ? "3600" : "0"));
    });
    auto *answerMode = new QComboBox;
    answerMode->addItem(tr("手动接听（弹窗）"), QStringLiteral("manual"));
    answerMode->addItem(tr("自动应答"), QStringLiteral("auto"));
    const bool autoAnswer = parameterValue(tail, "answermode").compare("auto", Qt::CaseInsensitive) == 0
        || parameterValue(tail, "answerdelay").toInt() > 0;
    answerMode->setCurrentIndex(autoAnswer ? 1 : 0);
    form->addRow(tr("来电应答"), answerMode);
    connect(answerMode, &QComboBox::activated, this, [answerMode, currentParts, editPart, refresh, this] {
        auto parameters = setParameter(currentParts().parameters, "answermode",
                                       answerMode->currentData().toString());
        parameters = setParameter(parameters, "sip_autoanswer", "no");
        parameters = setParameter(parameters, "answerdelay", {});
        editPart(&AccountLine::parameters, parameters);
        refreshLater(this, refresh);
    });
    auto *advancedButton = new QToolButton;
    advancedButton->setText(tr("高级账号设置"));
    advancedButton->setCheckable(true);
    advancedButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    advancedButton->setArrowType(Qt::RightArrow);
    auto *advancedPanel = new QWidget;
    auto *advanced = new QFormLayout(advancedPanel);
    advancedPanel->hide();
    connect(advancedButton, &QToolButton::toggled, advancedPanel, [advancedButton, advancedPanel](bool open) {
        advancedPanel->setVisible(open);
        advancedButton->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    });
    for (const auto &field : fields) {
        const QString key = QString::fromUtf8(field.key);
        if (qstrcmp(field.group, "Accounts") || key == "transport" || key == "answermode")
            continue;
        if (key == "auth_pass") {
            QString password = parameterValue(tail, key);
            if (password.isEmpty() && uri.captured(2).contains(u':'))
                password = uri.captured(2).section(u':', 1);
            formField(form, tr("密码"), password, "secret", {}, {},
                      [currentParts, editPart, key](const QString &value) {
                const auto parts = currentParts();
                const auto current = matchUri(parts.address);
                if (current.captured(2).contains(u':'))
                    editPart(&AccountLine::address, current.captured(1) + ":" + current.captured(2).section(u':', 0, 0)
                                + "@" + current.captured(3) + current.captured(4));
                editPart(&AccountLine::parameters, setParameter(parts.parameters, key, value));
            });
            continue;
        }
        configField(key == "dtmfmode" ? form : advanced, key, parameterValue(tail, key), field.kind, field.choices, field.example, catalog,
                  [currentParts, editPart, key, registerAccount](const QString &value) {
            editPart(&AccountLine::parameters, setParameter(currentParts().parameters, key, value));
            if (key == "regint") {
                QSignalBlocker guard(registerAccount);
                registerAccount->setChecked(value != "0");
            }
        });
    }
    // Keep the advanced interval and the registration toggle in sync.
    connect(registerAccount, &QCheckBox::toggled, this, [this, refresh] { refreshLater(this, refresh); });
    form->addRow(advancedButton);
    form->addRow(advancedPanel);
    auto *raw = new QLineEdit(line);
    raw->setEchoMode(QLineEdit::Password);
    auto *show = new QCheckBox(tr("显示账号配置原文"));
    advanced->addRow(show);
    advanced->addRow(tr("账号配置原文"), raw);
    connect(show, &QCheckBox::toggled, raw, [&accounts, index, raw](bool visible) {
        raw->setText(accounts.at(index));
        raw->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(raw, &QLineEdit::editingFinished, this, [this, &accounts, raw, index, refresh] {
        if (!raw->hasAcceptableInput() || raw->echoMode() != QLineEdit::Normal)
            return;
        if (accounts.at(index) != raw->text()) {
            accounts[index] = raw->text();
            refreshLater(this, refresh);
        }
    });
    auto *remove = new QPushButton(tr("删除账号"));
    form->addRow(remove);
    connect(remove, &QPushButton::clicked, this, [this, &accounts, &selectedAccount, index, refresh] {
        if (QMessageBox::question(this, tr("删除账号"), tr("从当前设置中删除此 SIP 账号？"))
            != QMessageBox::Yes)
            return;
        accounts.removeAt(index);
        selectedAccount = -1;
        refreshLater(this, refresh);
    });
}
