#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include <optional>

namespace whatsie::core {

/// Represents a single isolated WhatsApp Web account/profile.
struct Account
{
    QString id;
    QString name;
    bool keepAlive = false; ///< True = keep running in background when inactive; false = unload to save RAM.

    bool operator==(const Account& other) const = default;
};

/// Persists and manages multiple WhatsApp Web accounts and their active state.
/// The primary account uses id "default" so existing single-profile sessions
/// remain intact without re-authenticating.
class AccountManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AccountManager)

public:
    explicit AccountManager(QObject* parent = nullptr);
    ~AccountManager() override = default;

    [[nodiscard]] const QVector<Account>& accounts() const { return m_accounts; }
    [[nodiscard]] const QString& activeAccountId() const { return m_activeId; }
    [[nodiscard]] Account activeAccount() const;
    [[nodiscard]] std::optional<Account> accountById(const QString& id) const;

    /// Switches the active account. No-op if `id` does not exist or is already active.
    void setActiveAccount(const QString& id);

    /// Creates a new account with a unique id and persists it.
    Account addAccount(const QString& name, bool keepAlive = false);

    /// Renames an existing account.
    bool renameAccount(const QString& id, const QString& newName);

    /// Sets whether `id` stays loaded in the background when switched away.
    bool setKeepAlive(const QString& id, bool keepAlive);

    /// Removes `id` if more than one account exists. Switches active account if needed.
    bool removeAccount(const QString& id);

    /// Storage subdirectory under AppDataLocation / CacheLocation for `accountId`.
    [[nodiscard]] static QString profileStorageSubdir(const QString& accountId);

    /// Default storage root paths for a given account (data dir, cache dir).
    [[nodiscard]] static QString accountDataPath(const QString& accountId);
    [[nodiscard]] static QString accountCachePath(const QString& accountId);

Q_SIGNALS:
    void activeAccountChanged(const QString& id);
    void accountsChanged();
    void accountKeepAliveChanged(const QString& id, bool keepAlive);
    void accountRemoved(const QString& id);

private:
    void load();
    void save() const;
    [[nodiscard]] QString configFilePath() const;
    [[nodiscard]] int indexOf(const QString& id) const;

    QVector<Account> m_accounts;
    QString m_activeId;
};

} // namespace whatsie::core
