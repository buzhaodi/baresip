#pragma once
#include <QStringList>
#include <memory>

struct config;

class ConfigStore {
public:
    explicit ConfigStore(QString directory);
    ~ConfigStore();
    bool load(QStringList &config, QStringList &accounts);
    QString location() const { return path; }

    struct SaveResult {
        QString error;
        bool configChanged = false;
        bool accountsChanged = false;
    };
    SaveResult save(const QStringList &config, const QStringList &accounts);

private:
    QString path;
    std::unique_ptr<const struct config> defaults;
    QByteArray originalConfig, originalAccounts;
    bool loaded = false;
};
