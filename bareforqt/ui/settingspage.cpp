#include "settingspage.h"
#include "accountsettings.h"
#include "advancedconfig.h"
#include "configform.h"
#include "config/configdocument.h"
#include "fields.h"
#include "formfield.h"

#include <QtWidgets>

SettingsPage::SettingsPage(const QString &directory, QWidget *parent)
    : QWidget(parent), store(directory)
{
    auto *layout = new QVBoxLayout(this);
    auto *heading = new QLabel(tr("设置"));
    heading->setObjectName("heading");
    layout->addWidget(heading);

    auto *columns = new QHBoxLayout;
    sections = new QTreeWidget;
    sections->setHeaderHidden(true);
    sections->setMinimumWidth(200);
    sections->setMaximumWidth(260);
    auto add = [](QTreeWidgetItem *parent, const QString &label, const QString &key) {
        auto *item = new QTreeWidgetItem(parent, {label});
        item->setData(0, Qt::UserRole, key);
        if (key.isEmpty())
            item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
        return item;
    };
    auto *root = sections->invisibleRootItem();
    auto *accountSection = add(root, tr("SIP 账号"), "Accounts");
    auto *media = add(root, tr("音视频"), "Media");
    add(media, tr("声音与麦克风"), "Audio");
    add(media, tr("摄像头与视频"), "Video");
    media->setExpanded(true);
    add(root, tr("录制"), "Recording");
    auto *communication = add(root, tr("通话与网络"), {});
    add(communication, tr("通话设置"), "Core");
    add(communication, tr("SIP 与 DNS"), "Network & SIP");
    add(communication, tr("媒体传输与 NAT"), "RTP & NAT");
    add(communication, tr("TLS 与加密"), "TLS & Encryption");
    auto *plugins = add(root, tr("高级模块"), {});
    add(plugins, tr("当前已加载模块"), "LoadedModules");
    add(plugins, tr("模块加载顺序"), "Modules");
    auto *audioModules = add(plugins, tr("音频设备与编码"), {});
    auto *videoModules = add(plugins, tr("视频设备与编码"), {});
    auto *networkModules = add(plugins, tr("网络与安全"), {});
    auto *miscModules = add(plugins, tr("应用与工具"), {});
    const QStringList videoNames = {"v4l2","dshow","avcapture","avcodec","avfilter","avformat","fakevideo",
        "gst","sdl","selfview","snapshot","swscale","vidbridge","vidinfo","av1","vp8","vp9","x11"};
    const QStringList networkNames = {"ice","stun","turn","natpmp","pcp","netroam","srtp","dtls_srtp","gzrtp",
        "httpd","httpreq","mqtt","ctrl_tcp","ctrl_dbus","serreg"};
    for (const auto &module : modules) {
        const QString name = QString::fromUtf8(module.name);
        if (name == "sndfile")
            continue;
        auto *category = module.application ? miscModules : audioModules;
        if (videoNames.contains(name))
            category = videoModules;
        else if (networkNames.contains(name))
            category = networkModules;
        add(category, name, name);
    }
    add(root, tr("配置文件原文"), "Raw");
    connect(sections, &QTreeWidget::itemClicked, this, [](QTreeWidgetItem *item, int) {
        if (item->data(0, Qt::UserRole).toString().isEmpty())
            item->setExpanded(!item->isExpanded());
    });
    details = new QScrollArea;
    details->setWidgetResizable(true);
    columns->addWidget(sections);
    columns->addWidget(details, 1);
    layout->addLayout(columns, 1);

    auto *buttons = new QHBoxLayout;
    status = new QLabel;
    status->setWordWrap(true);
    auto *reload = new QPushButton(tr("重新载入"));
    auto *scanDevices = new QPushButton(tr("重新扫描设备"));
    auto *saveButton = new QPushButton(tr("保存设置"));
    saveButton->setProperty("primary", true);
    applyButton = new QPushButton(tr("重启应用设置"));
    applyButton->setEnabled(false);
    buttons->addWidget(status, 1);
    buttons->addWidget(scanDevices);
    buttons->addWidget(reload);
    buttons->addWidget(saveButton);
    buttons->addWidget(applyButton);
    layout->addLayout(buttons);
    connect(sections, &QTreeWidget::currentItemChanged, this, &SettingsPage::showSection);
    connect(scanDevices, &QPushButton::clicked, this, &SettingsPage::scanDevicesRequested);
    connect(reload, &QPushButton::clicked, this, &SettingsPage::load);
    connect(saveButton, &QPushButton::clicked, this, &SettingsPage::save);
    connect(applyButton, &QPushButton::clicked, this, &SettingsPage::applyRequested);
    sections->setCurrentItem(accountSection);
}

void SettingsPage::load()
{
    const bool loaded = store.load(config, accounts);
    auto directory = ConfigDocument::values(config, "snd_path").value(0);
    if (directory.size() >= 2 && directory.startsWith(u'"') && directory.endsWith(u'"'))
        directory = directory.mid(1, directory.size() - 2);
    if (directory.isEmpty())
        directory = QDir(store.location()).filePath("recordings");
    QSettings recording(QDir(store.location()).filePath("bareforqt-recording.ini"), QSettings::IniFormat);
    const auto savedDirectory = recording.value("directory", directory).toString();
    savedRecording = {QDir(store.location()).absoluteFilePath(savedDirectory.isEmpty() ? directory : savedDirectory),
                      recording.value("automatic", false).toBool(), recording.value("stereo", false).toBool()};
    draftRecording = savedRecording;
    selectedAccount = -1;
    status->setText(loaded ? QDir::toNativeSeparators(store.location()) : tr("无法读取配置文件。"));
    showSection();
}

QWidget *SettingsPage::recordingPage()
{
    auto *page = new QWidget;
    auto *layout = new QFormLayout(page);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    formField(layout, tr("录制保存目录"), draftRecording.directory, "directory", {},
              QDir(store.location()).filePath("recordings"), [this](const QString &value) {
        draftRecording.directory = value.trimmed();
    });

    auto *automatic = new QCheckBox(tr("通话接通后自动开始录制"));
    automatic->setChecked(draftRecording.automatic);
    connect(automatic, &QCheckBox::toggled, page, [this](bool enabled) { draftRecording.automatic = enabled; });
    layout->addRow(automatic);

    auto *stereo = new QCheckBox(tr("左右声道分离（左声道本端，右声道对端）"));
    stereo->setChecked(draftRecording.stereo);
    connect(stereo, &QCheckBox::toggled, page, [this](bool enabled) { draftRecording.stereo = enabled; });
    layout->addRow(stereo);

    auto *hint = new QLabel(tr("视频通话保存为含双方声音的 MP4，语音通话保存为 WAV。关闭声道分离时，双方声音混合到一个声道。"));
    hint->setWordWrap(true);
    layout->addRow(hint);
    return page;
}

void SettingsPage::setAccounts(const QVector<SipAccount> &live)
{
    auto same = [](const SipAccount &a, const SipAccount &b) {
        return a.address == b.address && a.status == b.status;
    };
    if (live.size() == sipAccounts.size()
        && std::equal(live.begin(), live.end(), sipAccounts.begin(), same))
        return;
    sipAccounts = live;
    for (auto *label : details->findChildren<QLabel *>("registrationState")) {
        const QString aor = label->property("address").toString();
        label->setText(tr("尚未应用"));
        for (const auto &account : sipAccounts) {
            if (account.address.section(u';', 0, 0) == aor.section(u';', 0, 0))
                label->setText(account.status);
        }
    }
}

void SettingsPage::setIdle(bool noCalls)
{
    idle = noCalls;
    applyButton->setEnabled(idle && applyPending);
}

void SettingsPage::setModules(const QStringList &modulesLoaded)
{
    activeModules = modulesLoaded;
    if (auto *form = dynamic_cast<ConfigForm *>(details->widget()))
        form->setActiveModules(activeModules);
}

void SettingsPage::showSection()
{
    if (!sections->currentItem())
        return;
    const QString key = sections->currentItem()->data(0, Qt::UserRole).toString();
    if (key.isEmpty())
        return;
    QWidget *page;
    if (key == "Accounts") {
        page = new AccountSettings(accounts, selectedAccount, sipAccounts, catalog, [this] { showSection(); });
    } else if (key == "Recording") {
        page = recordingPage();
    } else if (key == "Raw") {
        page = new AdvancedConfig(config);
    } else {
        page = new ConfigForm(config, key, sections->currentItem()->text(0), activeModules, catalog);
    }
    page->setObjectName("card");
    details->setWidget(page);
}

void SettingsPage::save()
{
    const auto result = store.save(config, accounts);
    if (!result.error.isEmpty()) {
        status->setText(result.error);
        return;
    }
    applyPending |= result.configChanged;
    setIdle(idle);
    const bool recordingChanged = !(draftRecording == savedRecording);
    if (recordingChanged) {
        QSettings recording(QDir(store.location()).filePath("bareforqt-recording.ini"), QSettings::IniFormat);
        if (draftRecording.directory.isEmpty())
            draftRecording.directory = QDir(store.location()).filePath("recordings");
        if (QDir::isRelativePath(draftRecording.directory))
            draftRecording.directory = QDir(store.location()).absoluteFilePath(draftRecording.directory);
        recording.setValue("directory", draftRecording.directory);
        recording.setValue("automatic", draftRecording.automatic);
        recording.setValue("stereo", draftRecording.stereo);
        recording.sync();
        if (recording.status() != QSettings::NoError) {
            status->setText(tr("无法保存录制设置。"));
            return;
        }
        savedRecording = draftRecording;
        showSection();
    }
    if (result.accountsChanged) {
        showSection();
        status->setText(tr("账号已保存，正在应用…"));
        emit accountsSaved(accounts.join(u'\n'));
    } else {
        status->setText(recordingChanged ? tr("录制设置已保存，下次录制时生效。")
                        : applyPending ? tr("已保存。重启客户端后生效。") : tr("没有需要保存的改动。"));
    }
}


void SettingsPage::setAccountUpdate(const QString &message)
{
    status->setText(applyPending ? message + tr(" 其他设置需重启生效。") : message);
}


void SettingsPage::setDeviceCatalog(const DeviceCatalog &devices)
{
    catalog = devices;
    showSection();
}
