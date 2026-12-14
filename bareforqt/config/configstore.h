#pragma once
#include <QStringList>

class ConfigStore {
public:
    explicit ConfigStore(QString directory);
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
    QByteArray originalConfig, originalAccounts;
    bool loaded = false;
};
