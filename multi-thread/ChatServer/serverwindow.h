#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QList>
#include <QMainWindow>
#include <Qt>

class ChatServer;
class QLabel;
class ServerLogHighlighter;
class SessionCardDelegate;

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

public slots:
    void applyColorScheme(Qt::ColorScheme scheme);

private slots:
    void onToggleServerClicked();
    void onClearLogClicked();
    void onSendNoticeClicked();
    void onThemeToggleClicked();
    void onLogFilterChanged();
    void onServerLogMessage(const QString& level, const QString& message);
    void onSessionsChanged();
    void onThreadStatsChanged(int activeWorkers, int poolTasks);

private:
    struct LogEntry {
        QString timestamp;
        QString level;
        QString formattedLine;
    };

    void appendLog(const QString& level, const QString& message);
    void rebuildLogView();
    bool matchesFilter(const QString& level) const;
    void updateServerRunningUi(bool running);
    void updateTelemetryCards(int activeWorkers, int poolTasks);

    Ui::ServerWindow* ui;
    ChatServer* m_server = nullptr;
    SessionCardDelegate* m_sessionDelegate = nullptr;
    ServerLogHighlighter* m_logHighlighter = nullptr;
    QLabel* m_authorLabel = nullptr;
    QList<LogEntry> m_logEntries;
    QString m_activeFilter = QStringLiteral("ALL");
    bool m_isDark = false;
};

#endif
