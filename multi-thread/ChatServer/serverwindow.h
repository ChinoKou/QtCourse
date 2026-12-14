#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QMainWindow>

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

private:
    void appendLog(const QString& level, const QString& message);
    void updateServerRunningUi(bool running);

    Ui::ServerWindow* ui;
    QLabel* m_authorLabel = nullptr;
    bool m_running = false;
};

#endif
