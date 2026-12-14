#include "engine.h"

#include <QMap>

extern "C" {
#include <re.h>
#include <baresip.h>
}

namespace {
using Accounts = QMap<QString, QString>;

bool indexAccounts(const QStringList &lines, Accounts &accounts)
{
    for (const auto &line : lines) {
        const auto raw = line.trimmed().toUtf8();
        if (raw.isEmpty() || raw.startsWith('#'))
            continue;
        struct sip_addr address;
        struct pl text;
        pl_set_str(&text, raw.constData());
        if (sip_addr_decode(&address, &text))
            return false;
        address.uri.params = address.uri.headers = pl_null;
        char *encoded = nullptr;
        const int err = re_sdprintf(&encoded, "%H", uri_encode, &address.uri);
        const auto aor = QString::fromUtf8(encoded);
        mem_deref(encoded);
        if (err || accounts.contains(aor))
            return false;
        accounts.insert(aor, line.trimmed());
    }
    return true;
}
}

void SipEngine::applyAccountChanges()
{
    if (!pendingAccounts)
        return;

    Accounts previous, desired;
    if (!indexAccounts(runtimeAccounts, previous) || !indexAccounts(*pendingAccounts, desired)) {
        pendingAccounts.reset();
        emit accountUpdate(tr("账号地址重复或无效。请检查设置后重新应用。"));
        return;
    }

    QVector<struct ua *> retired, added;
    for (auto entry = previous.cbegin(); entry != previous.cend(); ++entry) {
        if (desired.value(entry.key()) == entry.value())
            continue;
        auto *agent = uag_find_aor(entry.key().toUtf8().constData());
        if (!agent)
            continue;
        if (!list_isempty(ua_calls(agent))) {
            if (!accountUpdateDeferred)
                emit accountUpdate(tr("该账号仍有通话，挂断后会自动应用账号修改。"));
            accountUpdateDeferred = true;
            return;
        }
        retired.append(agent);
    }

    for (auto entry = desired.cbegin(); entry != desired.cend(); ++entry) {
        if (previous.value(entry.key()) == entry.value())
            continue;
        struct ua *agent = nullptr;
        if (ua_alloc(&agent, entry.value().toUtf8().constData())) {
            for (auto *created : added)
                ua_destroy(created);
            pendingAccounts.reset();
            emit accountUpdate(tr("文件已保存，但无法应用账号。请检查 SIP 地址、传输协议及媒体设置。"));
            return;
        }
        added.append(agent);
    }

    for (auto *agent : retired)
        ua_destroy(agent);
    bool failed = false;
    for (auto *agent : added) {
        const auto *account = ua_account(agent);
        if (account_regint(account))
            failed |= (account_prio(account) ? ua_fallback(agent) : ua_register(agent)) != 0;
    }
    runtimeAccounts = *pendingAccounts;
    pendingAccounts.reset();
    accountUpdateDeferred = false;
    emit accountUpdate(failed ? tr("账号已应用，但至少有一个账号无法发起注册。")
                              : tr("账号已应用。注册状态会自动更新。"));
}
