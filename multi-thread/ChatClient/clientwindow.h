#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>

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

private:
    void appendChatLine(const QString& line);
    void setLoginStatus(const QString& text, bool isError);
    void updateConnectionUi(bool connected);

    Ui::ClientWindow* ui;
    QLabel* m_authorLabel = nullptr;
    QString m_username;
};

#endif
