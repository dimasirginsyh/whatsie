#include "core/accounts/account_manager.h"

#include "core/logging.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

using namespace Qt::StringLiterals;

namespace whatsie::core {

namespace {
constexpr auto kDefaultAccountId = "default";
constexpr auto kDefaultAccountName = "Default";
constexpr auto kAccountsFileName = "accounts.json";
} // namespace

AccountManager::AccountManager(QObject* parent)
    : QObject(parent)
{
    load();
}

Account AccountManager::activeAccount() const
{
    if (const auto acc = accountById(m_activeId)) {
        return *acc;
    }
    return m_accounts.isEmpty() ? Account{QString::fromLatin1(kDefaultAccountId),
                                          tr(kDefaultAccountName), false}
                                : m_accounts.first();
}

std::optional<Account> AccountManager::accountById(const QString& id) const
{
    const int idx = indexOf(id);
    if (idx < 0) {
        return std::nullopt;
    }
    return m_accounts.at(idx);
}

void AccountManager::setActiveAccount(const QString& id)
{
    if (id == m_activeId || indexOf(id) < 0) {
        return;
    }
    m_activeId = id;
    save();
    Q_EMIT activeAccountChanged(m_activeId);
}

Account AccountManager::addAccount(const QString& name, bool keepAlive)
{
    const QString trimmed = name.trimmed();
    const QString id = u"acc_"_s + QUuid::createUuid().toString(QUuid::Id128).left(12);
    const Account acc{id, trimmed.isEmpty() ? tr("Account %1").arg(m_accounts.size() + 1) : trimmed,
                      keepAlive};
    m_accounts.append(acc);
    save();
    Q_EMIT accountsChanged();
    return acc;
}

bool AccountManager::renameAccount(const QString& id, const QString& newName)
{
    const int idx = indexOf(id);
    const QString trimmed = newName.trimmed();
    if (idx < 0 || trimmed.isEmpty() || m_accounts[idx].name == trimmed) {
        return false;
    }
    m_accounts[idx].name = trimmed;
    save();
    Q_EMIT accountsChanged();
    return true;
}

bool AccountManager::setKeepAlive(const QString& id, bool keepAlive)
{
    const int idx = indexOf(id);
    if (idx < 0 || m_accounts[idx].keepAlive == keepAlive) {
        return false;
    }
    m_accounts[idx].keepAlive = keepAlive;
    save();
    Q_EMIT accountKeepAliveChanged(id, keepAlive);
    Q_EMIT accountsChanged();
    return true;
}

bool AccountManager::removeAccount(const QString& id)
{
    if (m_accounts.size() <= 1) {
        return false;
    }
    const int idx = indexOf(id);
    if (idx < 0) {
        return false;
    }
    m_accounts.removeAt(idx);
    const bool wasActive = (m_activeId == id);
    if (wasActive) {
        m_activeId = m_accounts.first().id;
    }
    save();
    Q_EMIT accountRemoved(id);
    Q_EMIT accountsChanged();
    if (wasActive) {
        Q_EMIT activeAccountChanged(m_activeId);
    }
    return true;
}

QString AccountManager::profileStorageSubdir(const QString& accountId)
{
    if (accountId.isEmpty() || accountId == QLatin1StringView(kDefaultAccountId)) {
        return u"/profile"_s;
    }
    return u"/accounts/"_s + accountId;
}

QString AccountManager::accountDataPath(const QString& accountId)
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + profileStorageSubdir(accountId);
}

QString AccountManager::accountCachePath(const QString& accountId)
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
           + profileStorageSubdir(accountId);
}

void AccountManager::load()
{
    m_accounts.clear();
    m_activeId.clear();

    QFile file(configFilePath());
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        if (doc.isObject()) {
            const QJsonObject root = doc.object();
            m_activeId = root.value(u"activeId"_s).toString();
            const QJsonArray arr = root.value(u"accounts"_s).toArray();
            for (const QJsonValue& val : arr) {
                const QJsonObject obj = val.toObject();
                const QString id = obj.value(u"id"_s).toString();
                const QString name = obj.value(u"name"_s).toString();
                const bool keepAlive = obj.value(u"keepAlive"_s).toBool(false);
                if (!id.isEmpty() && indexOf(id) < 0) {
                    m_accounts.append(Account{id, name.isEmpty() ? id : name, keepAlive});
                }
            }
        }
    }

    if (m_accounts.isEmpty()) {
        m_accounts.append(
            Account{QString::fromLatin1(kDefaultAccountId), tr(kDefaultAccountName), false});
    }
    if (indexOf(m_activeId) < 0) {
        m_activeId = m_accounts.first().id;
    }
}

void AccountManager::save() const
{
    const QString path = configFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    QJsonArray arr;
    for (const Account& acc : m_accounts) {
        QJsonObject obj;
        obj.insert(u"id"_s, acc.id);
        obj.insert(u"name"_s, acc.name);
        obj.insert(u"keepAlive"_s, acc.keepAlive);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(u"activeId"_s, m_activeId);
    root.insert(u"accounts"_s, arr);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(lcCore) << "failed to save accounts:" << path << file.errorString();
        return;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        qCWarning(lcCore) << "failed to commit accounts:" << path << file.errorString();
    }
}

QString AccountManager::configFilePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/"_s
           + QLatin1StringView(kAccountsFileName);
}

int AccountManager::indexOf(const QString& id) const
{
    for (int i = 0; i < m_accounts.size(); ++i) {
        if (m_accounts.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

} // namespace whatsie::core
