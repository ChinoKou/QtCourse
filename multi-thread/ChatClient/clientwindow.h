#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>
#include <QStringList>
#include <Qt>

class ChatBubbleDelegate;
class ChatClient;
class MemberDelegate;
class QLabel;
class QListWidgetItem;
class QResizeEvent;

QT_BEGIN_NAMESPACE
namespace Ui {
class ClientWindow;
}
QT_END_NAMESPACE

class ClientWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit ClientWindow(QWidget* parent = nullptr);
    ~ClientWindow() override;

public slots:
    void applyColorScheme(Qt::ColorScheme scheme);

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onConnectClicked();
    void onDisconnectClicked();
    void onSendClicked();
    void onThemeToggleClicked();
    void onSelectBroadcastClicked();
    void onTargetComboChanged(int index);
    void onUserListItemClicked(QListWidgetItem* item);
    void onCurrentUserItemChanged(QListWidgetItem* current, QListWidgetItem* previous);
    void onUserSelectionChanged();
    void onLoginSucceeded(const QString& username, const QStringList& users);
    void onLoginFailed(const QString& errorMessage);
    void onSocketDisconnected(bool expected);
    void onChatReceived(const QString& sender, const QString& text, const QString& timestamp);
    void onPrivateChatReceived(const QString& sender, const QString& target, const QString& text, const QString& timestamp);
    void onUserJoined(const QString& username, const QStringList& users, const QString& timestamp);
    void onUserLeft(const QString& username, const QStringList& users, const QString& timestamp);
    void onSystemReceived(const QString& text, const QString& timestamp);
    void onServerErrorReceived(const QString& message);
    void onConnectionError(const QString& errorMessage);

private:
    void refreshOnlineUsers(const QStringList& users);
    void addBubbleMessage(int kind,
                          const QString& sender,
                          const QString& target,
                          const QString& text,
                          const QString& timestamp,
                          bool isMine,
                          const QString& accessibleText);
    void updateTargetModeUi();
    void setLoginStatus(const QString& text, bool isError);
    void setConnectingBusy(bool busy);
    void updateConnectionUi(bool connected);

    Ui::ClientWindow* ui;
    ChatClient* m_client = nullptr;
    ChatBubbleDelegate* m_bubbleDelegate = nullptr;
    MemberDelegate* m_memberDelegate = nullptr;
    QLabel* m_authorLabel = nullptr;
    QString m_username;
    bool m_isDark = false;
};

#endif
