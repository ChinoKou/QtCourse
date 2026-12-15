#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>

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
    void onSocketConnected();
    void onSocketDisconnected(bool expected);
    void onFrameReceived(const QByteArray& frame);
    void onConnectionError(const QString& errorMessage);

private:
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
