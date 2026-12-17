#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>
#include <QStringList>

class ChatClient;
class QLabel;
class QListWidgetItem;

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

private slots:
    void onConnectClicked();
    void onDisconnectClicked();
    void onSendClicked();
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
    void appendChatLine(const QString& line);
    void setLoginStatus(const QString& text, bool isError);
    void setConnectingBusy(bool busy);
    void updateConnectionUi(bool connected);

    Ui::ClientWindow* ui;
    ChatClient* m_client = nullptr;
    QLabel* m_authorLabel = nullptr;
    QString m_username;
};

#endif
