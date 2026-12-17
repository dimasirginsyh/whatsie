#pragma once

#include <QHash>
#include <QWidget>

class QHBoxLayout;
class QPushButton;

namespace whatsie::core {
class AccountManager;
class ThemeService;
} // namespace whatsie::core

namespace whatsie::ui {

/// Compact top bar for switching, adding, renaming, removing, and configuring
/// background keep-alive for multiple WhatsApp accounts.
class AccountBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AccountBar)

public:
    AccountBar(core::AccountManager& accounts, core::ThemeService& theme, QWidget* parent = nullptr);
    ~AccountBar() override = default;

    void setUnreadCount(const QString& accountId, int count);

Q_SIGNALS:
    void removeAccountRequested(const QString& accountId);

private:
    void rebuildButtons();
    void updateButtonStyles();
    void promptAddAccount();
    void showContextMenu(const QString& accountId, const QPoint& globalPos);

    core::AccountManager& m_accounts;
    core::ThemeService& m_theme;
    QHBoxLayout* m_buttonsLayout = nullptr;
    QPushButton* m_addButton = nullptr;
    QHash<QString, QPushButton*> m_buttons;
    QHash<QString, int> m_unreadCounts;
};

} // namespace whatsie::ui
