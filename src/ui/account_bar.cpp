#include "ui/account_bar.h"

#include "core/accounts/account_manager.h"
#include "core/theme/theme_service.h"

#include <QAction>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>

using namespace Qt::StringLiterals;

namespace whatsie::ui {

AccountBar::AccountBar(core::AccountManager& accounts, core::ThemeService& theme, QWidget* parent)
    : QWidget(parent)
    , m_accounts(accounts)
    , m_theme(theme)
{
    setFixedHeight(38);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(8, 4, 8, 4);
    root->setSpacing(6);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(u"QScrollArea { background: transparent; }"_s);

    auto* container = new QWidget(scroll);
    container->setStyleSheet(u"background: transparent;"_s);
    m_buttonsLayout = new QHBoxLayout(container);
    m_buttonsLayout->setContentsMargins(0, 0, 0, 0);
    m_buttonsLayout->setSpacing(6);
    m_buttonsLayout->addStretch();
    scroll->setWidget(container);

    m_addButton = new QPushButton(tr("+ Account"), this);
    m_addButton->setCursor(Qt::PointingHandCursor);
    m_addButton->setToolTip(tr("Add another WhatsApp account"));
    connect(m_addButton, &QPushButton::clicked, this, &AccountBar::promptAddAccount);

    root->addWidget(scroll, 1);
    root->addWidget(m_addButton, 0);

    connect(&m_accounts, &core::AccountManager::accountsChanged, this, &AccountBar::rebuildButtons);
    connect(&m_accounts, &core::AccountManager::activeAccountChanged, this,
            [this](const QString&) { updateButtonStyles(); });
    connect(&m_theme, &core::ThemeService::effectiveSchemeChanged, this,
            [this](Qt::ColorScheme) { updateButtonStyles(); });

    rebuildButtons();
}

void AccountBar::setUnreadCount(const QString& accountId, int count)
{
    if (m_unreadCounts.value(accountId, 0) == count) {
        return;
    }
    m_unreadCounts.insert(accountId, count);
    if (QPushButton* btn = m_buttons.value(accountId, nullptr)) {
        if (const auto acc = m_accounts.accountById(accountId)) {
            QString label = acc->keepAlive ? u"● "_s + acc->name : acc->name;
            if (count > 0) {
                label += u" (%1)"_s.arg(count);
            }
            btn->setText(label);
        }
    }
}

void AccountBar::rebuildButtons()
{
    for (QPushButton* btn : std::as_const(m_buttons)) {
        m_buttonsLayout->removeWidget(btn);
        btn->deleteLater();
    }
    m_buttons.clear();

    const auto& accounts = m_accounts.accounts();
    for (int i = 0; i < accounts.size(); ++i) {
        const core::Account& acc = accounts.at(i);
        const int unread = m_unreadCounts.value(acc.id, 0);
        QString label = acc.keepAlive ? u"● "_s + acc.name : acc.name;
        if (unread > 0) {
            label += u" (%1)"_s.arg(unread);
        }

        auto* btn = new QPushButton(label, this);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setContextMenuPolicy(Qt::CustomContextMenu);
        btn->setToolTip(acc.keepAlive
                            ? tr("%1 — Running in background (right-click for options)").arg(acc.name)
                            : tr("%1 — Sleeps when inactive to save RAM (right-click for options)")
                                  .arg(acc.name));

        const QString id = acc.id;
        connect(btn, &QPushButton::clicked, this, [this, id] { m_accounts.setActiveAccount(id); });
        connect(btn, &QPushButton::customContextMenuRequested, this,
                [this, btn, id](const QPoint& pos) { showContextMenu(id, btn->mapToGlobal(pos)); });

        m_buttonsLayout->insertWidget(i, btn);
        m_buttons.insert(id, btn);
    }

    updateButtonStyles();
}

void AccountBar::updateButtonStyles()
{
    const bool dark = m_theme.isDark();
    const QString barBg = dark ? u"#111B21"_s : u"#F0F2F5"_s;
    const QString border = dark ? u"#222E35"_s : u"#D1D7DB"_s;
    const QString text = dark ? u"#E9EDEF"_s : u"#111B21"_s;
    const QString inactiveBg = dark ? u"#202C33"_s : u"#FFFFFF"_s;
    const QString hoverBg = dark ? u"#2A3942"_s : u"#E9EDEF"_s;
    const QString activeBg = u"#00A884"_s;
    const QString activeText = u"#FFFFFF"_s;

    setStyleSheet(u"AccountBar { background: %1; border-bottom: 1px solid %2; }"_s.arg(barBg, border));

    const QString addStyle =
        u"QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: 6px; "
        u"padding: 4px 10px; font-weight: 600; } "
        u"QPushButton:hover { background: %4; }"_s.arg(inactiveBg, text, border, hoverBg);
    m_addButton->setStyleSheet(addStyle);

    const QString& activeId = m_accounts.activeAccountId();
    for (auto it = m_buttons.cbegin(); it != m_buttons.cend(); ++it) {
        const bool isActive = (it.key() == activeId);
        it.value()->setStyleSheet(
            isActive
                ? u"QPushButton { background: %1; color: %2; border: none; border-radius: 6px; "
                  u"padding: 4px 12px; font-weight: 600; }"_s.arg(activeBg, activeText)
                : u"QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: 6px; "
                  u"padding: 4px 12px; } "
                  u"QPushButton:hover { background: %4; }"_s.arg(inactiveBg, text, border, hoverBg));
    }
}

void AccountBar::promptAddAccount()
{
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Add WhatsApp Account"), tr("Account name (e.g. Work, Personal):"),
        QLineEdit::Normal, QString(), &ok);
    if (!ok) {
        return;
    }
    const core::Account acc = m_accounts.addAccount(name, false);
    m_accounts.setActiveAccount(acc.id);
}

void AccountBar::showContextMenu(const QString& accountId, const QPoint& globalPos)
{
    const auto acc = m_accounts.accountById(accountId);
    if (!acc) {
        return;
    }

    QMenu menu(this);
    QAction* keepAliveAction = menu.addAction(tr("Keep running in background"));
    keepAliveAction->setCheckable(true);
    keepAliveAction->setChecked(acc->keepAlive);
    connect(keepAliveAction, &QAction::toggled, this,
            [this, accountId](bool on) { m_accounts.setKeepAlive(accountId, on); });

    menu.addSeparator();

    QAction* renameAction = menu.addAction(tr("Rename account..."));
    connect(renameAction, &QAction::triggered, this, [this, accountId, oldName = acc->name] {
        bool ok = false;
        const QString newName = QInputDialog::getText(this, tr("Rename Account"), tr("Account name:"),
                                                      QLineEdit::Normal, oldName, &ok);
        if (ok && !newName.trimmed().isEmpty()) {
            m_accounts.renameAccount(accountId, newName);
        }
    });

    QAction* removeAction = menu.addAction(tr("Remove account"));
    removeAction->setEnabled(m_accounts.accounts().size() > 1);
    connect(removeAction, &QAction::triggered, this, [this, accountId, name = acc->name] {
        const auto reply = QMessageBox::question(
            this, tr("Remove Account"),
            tr("Remove \"%1\" and delete its local session data?").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            Q_EMIT removeAccountRequested(accountId);
        }
    });

    menu.exec(globalPos);
}

} // namespace whatsie::ui
