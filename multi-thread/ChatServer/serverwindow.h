#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QMainWindow>

class ChatServer;
class QLabel;

QT_BEGIN_NAMESPACE
namespace Ui {
class ServerWindow;
}
QT_END_NAMESPACE

class ServerWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit ServerWindow(QWidget* parent = nullptr);
    ~ServerWindow() override;

private slots:
    void onToggleServerClicked();
    void onClearLogClicked();
    void onSendNoticeClicked();
    void onServerLogMessage(const QString& level, const QString& message);
    void onSessionsChanged();
    void onThreadStatsChanged(int activeWorkers, int poolTasks);

private:
    void appendLog(const QString& level, const QString& message);
    void updateServerRunningUi(bool running);

    Ui::ServerWindow* ui;
    ChatServer* m_server = nullptr;
    QLabel* m_authorLabel = nullptr;
};

#endif
