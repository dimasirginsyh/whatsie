#pragma once

#include <QObject>

#include <memory>
#include <unordered_map>

namespace whatsie::core {
class DndController;
class INotifier;
class NotificationService;
class Settings;
} // namespace whatsie::core
namespace whatsie::web {
class NotificationPresenter;
class WebProfile;
} // namespace whatsie::web

namespace whatsie::ui {

class TrayController;

/// Wires the notification stack: platform backend (or tray fallback),
/// service, and per-profile WebEngine presenters. Keeps MainWindow thin.
class NotificationHub : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NotificationHub)

public:
    NotificationHub(core::Settings& settings, core::DndController& dnd, TrayController& tray,
                    QObject* parent = nullptr);
    ~NotificationHub() override;

    void attachProfile(web::WebProfile& profile);
    void detachProfile(web::WebProfile& profile);

    [[nodiscard]] core::NotificationService& service() { return *m_service; }
    /// Settings → "Send test notification".
    void sendTest();

Q_SIGNALS:
    /// A notification was clicked; the window should come to the front.
    void activated();

private:
    std::unique_ptr<core::INotifier> m_platformNotifier;
    std::unique_ptr<core::INotifier> m_trayNotifier;
    std::unique_ptr<core::NotificationService> m_service;
    std::unordered_map<web::WebProfile*, std::unique_ptr<web::NotificationPresenter>> m_presenters;
    quint64 m_testId = 0;
};

} // namespace whatsie::ui
