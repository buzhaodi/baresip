#include "configstore.h"
#include "accountdocument.h"
#include "configdocument.h"

#include <QDir>
#include <QFileInfo>
#include <QLockFile>
#include <QObject>
#include <QSaveFile>

extern "C" {
#include <re.h>
#include <baresip.h>
}

namespace {
QByteArray readFile(const QString &path, bool *ok)
{
    QFile file(path);
    *ok = !file.exists() || file.open(QIODevice::ReadOnly);
    if (!file.isOpen())
        return {};
    const QByteArray data = file.readAll();
    *ok = file.error() == QFile::NoError;
    return data;
}

bool atomicWrite(const QString &path, const QByteArray &data)
{
    const QFileInfo metadata(path);
    const auto permissions = metadata.exists() ? metadata.permissions() : QFile::ReadOwner | QFile::WriteOwner;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.setPermissions(permissions)
        && file.write(data) == data.size() && file.commit();
}

QString fileTarget(const QString &path)
{
    const QFileInfo file(path);
    return file.isSymLink() ? file.symLinkTarget() : path;
}
}

// The settings page is constructed before the SIP thread starts, so this is
// a copy of Baresip's defaults, independent of the mutable live configuration.
ConfigStore::ConfigStore(QString directory)
    : path(std::move(directory)), defaults(std::make_unique<const struct config>(*conf_config()))
{
}

ConfigStore::~ConfigStore() = default;

bool ConfigStore::load(QStringList &config, QStringList &accounts)
{
    bool configOk, accountsOk;
    originalConfig = readFile(QDir(path).filePath("config"), &configOk);
    originalAccounts = readFile(QDir(path).filePath("accounts"), &accountsOk);
    const auto configText = QString::fromUtf8(originalConfig);
    const auto accountText = QString::fromUtf8(originalAccounts);
    loaded = configOk && accountsOk && configText.toUtf8() == originalConfig
                                    && accountText.toUtf8() == originalAccounts;
    if (loaded) {
        config = configText.split(u'\n');
        accounts = accountText.split(u'\n');
    }
    return loaded;
}

ConfigStore::SaveResult ConfigStore::save(const QStringList &config, const QStringList &accounts)
{
    if (!loaded)
        return {QObject::tr("请先载入配置。")};
    const QDir directory(path);
    const QString configPath = fileTarget(directory.filePath("config"));
    const QString accountPath = fileTarget(directory.filePath("accounts"));
    QLockFile lock(directory.filePath(".bareforqt-config.lock"));
    if (!lock.tryLock()) {
        return {QObject::tr("无法锁定配置目录。")};
    }
    bool ok;
    const bool configExisted = QFileInfo::exists(configPath);
    if (readFile(configPath, &ok) != originalConfig || !ok
        || readFile(accountPath, &ok) != originalAccounts || !ok) {
        return {QObject::tr("配置已被其他程序修改，请重新载入后再保存。")};
    }
    const auto newConfig = config.join(u'\n').toUtf8();
    const auto newAccounts = accounts.join(u'\n').toUtf8();
    if (newConfig != originalConfig) {
        if (ConfigDocument::hasInvalidLine(config))
            return {QObject::tr("配置中有一行缺少键名或值。")};
        struct conf *parsed = nullptr;
        int error = newConfig.isEmpty() ? 0 : conf_alloc_buf(&parsed,
            reinterpret_cast<const uint8_t *>(newConfig.constData()), newConfig.size());
        if (!error && parsed) {
            auto candidate = *defaults;
            error = config_parse_conf(&candidate, parsed);
        }
        mem_deref(parsed);
        if (error)
            return {QObject::tr("Baresip 无法解析配置文件。")};
    }
    if (newAccounts != originalAccounts && AccountDocument::hasInvalidAddress(accounts))
        return {QObject::tr("存在无效的 SIP 账号地址。")};

    const bool configChanged = newConfig != originalConfig;
    if (configChanged && !atomicWrite(configPath, newConfig)) {
        return {QObject::tr("无法保存配置。")};
    }
    if (newAccounts != originalAccounts && !atomicWrite(accountPath, newAccounts)) {
        const bool restored = !configChanged || (configExisted
             ? atomicWrite(configPath, originalConfig) : QFile::remove(configPath));
        return {restored ? QObject::tr("无法保存账号，旧配置已恢复。")
                         : QObject::tr("无法保存账号，且未能恢复旧配置。")};
    }
    const bool accountsChanged = newAccounts != originalAccounts;
    originalConfig = newConfig;
    originalAccounts = newAccounts;
    return {{}, configChanged, accountsChanged};
}
