#include "serverwindow.h"

#include <QDateTime>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>

#include "chatprotocol.h"
#include "chatserver.h"
#include "ui_serverwindow.h"

ServerWindow::ServerWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::ServerWindow), m_server(new ChatServer(this)) {
    ui->setupUi(this);
    ui->spinPort->setValue(ChatProtocol::DEFAULT_PORT);
    ui->splitterBody->setStretchFactor(0, 1);
    ui->splitterBody->setStretchFactor(1, 2);

    const QString authorInfo = QStringLiteral("%1  %2  %3")
                                   .arg(ChatProtocol::revealSecret("hOzkktyE"),
                                        ChatProtocol::revealSecret("X0VeQF0cQFpLVVVUXw=="),
                                        ChatProtocol::revealSecret("hcjDkNKbkd/XgsnvWZLj2Q=="));
    m_authorLabel = new QLabel(authorInfo, this);
    m_authorLabel->setObjectName(QStringLiteral("labelAuthorStatus"));
    statusBar()->addPermanentWidget(m_authorLabel);

    connect(ui->btnToggleServer, &QPushButton::clicked, this, &ServerWindow::onToggleServerClicked);
    connect(ui->btnClearLog, &QPushButton::clicked, this, &ServerWindow::onClearLogClicked);
    connect(ui->btnSendNotice, &QPushButton::clicked, this, &ServerWindow::onSendNoticeClicked);
    connect(ui->editBroadcast, &QLineEdit::returnPressed, this, &ServerWindow::onSendNoticeClicked);

    connect(m_server, &ChatServer::logMessage, this, &ServerWindow::onServerLogMessage);
    connect(m_server, &ChatServer::sessionsChanged, this, &ServerWindow::onSessionsChanged);
    connect(m_server, &ChatServer::threadStatsChanged, this, &ServerWindow::onThreadStatsChanged);

    updateServerRunningUi(false);
    appendLog(QStringLiteral("INFO"), QStringLiteral("服务端初始化完成，默认端口 %1").arg(ChatProtocol::DEFAULT_PORT));
}

ServerWindow::~ServerWindow() {
    m_server->stopServer();
    delete ui;
}

void ServerWindow::onToggleServerClicked() {
    if (m_server->isRunning()) {
        m_server->stopServer();
        updateServerRunningUi(false);
        return;
    }

    const QString hostStr = ui->comboHost->currentText();
    const QHostAddress address = (hostStr == QStringLiteral("0.0.0.0")) ? QHostAddress::AnyIPv4 : QHostAddress(hostStr);
    const quint16 port = static_cast<quint16>(ui->spinPort->value());
    QString errorMessage;
    if (!m_server->startServer(address, port, &errorMessage)) {
        updateServerRunningUi(false);
        QMessageBox::warning(this, QStringLiteral("启动失败"), QStringLiteral("无法监听 %1:%2\n%3").arg(hostStr).arg(port).arg(errorMessage));
        return;
    }
    updateServerRunningUi(true);
}

void ServerWindow::onClearLogClicked() {
    ui->editServerLog->clear();
    appendLog(QStringLiteral("INFO"), QStringLiteral("运行日志已清空"));
}

void ServerWindow::onSendNoticeClicked() {
    const QString text = ui->editBroadcast->text().trimmed();
    if (text.isEmpty()) {
        appendLog(QStringLiteral("WARN"), QStringLiteral("系统通知内容为空，未发送"));
        return;
    }
    m_server->broadcastNotice(text);
    ui->editBroadcast->clear();
}

void ServerWindow::onServerLogMessage(const QString& level, const QString& message) {
    appendLog(level, message);
}

void ServerWindow::onSessionsChanged() {
    ui->listOnlineUsers->clear();
    const QList<ClientSessionInfo> sessions = m_server->sessionsSnapshot();
    for (const ClientSessionInfo& s : sessions) {
        const QString namePart = s.username.isEmpty() ? QStringLiteral("未命名#%1").arg(s.clientId) : s.username;
        const QString rowText = QStringLiteral("%1  (%2:%3)  [线程 %4]  收:%5 发:%6")
                                    .arg(namePart)
                                    .arg(s.peerAddress)
                                    .arg(s.peerPort)
                                    .arg(s.threadTag)
                                    .arg(s.rxCount)
                                    .arg(s.txCount);
        ui->listOnlineUsers->addItem(rowText);
    }
    ui->groupOnlineUsers->setTitle(QStringLiteral("在线客户端 (%1)").arg(sessions.size()));
}

void ServerWindow::onThreadStatsChanged(int activeWorkers, int poolTasks) {
    ui->labelThreadStats->setText(QStringLiteral("工作线程: %1 | 线程池任务: %2").arg(activeWorkers).arg(poolTasks));
}

void ServerWindow::appendLog(const QString& level, const QString& message) {
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    ui->editServerLog->appendPlainText(QStringLiteral("[%1] [%2] %3").arg(timestamp, level, message));
}

void ServerWindow::updateServerRunningUi(bool running) {
    ui->comboHost->setEnabled(!running);
    ui->spinPort->setEnabled(!running);
    ui->btnSendNotice->setEnabled(running);
    ui->editBroadcast->setEnabled(running);
    ui->btnToggleServer->setText(running ? QStringLiteral("停止服务器") : QStringLiteral("启动服务器"));
    if (running) {
        const QString addr = QStringLiteral("%1:%2").arg(ui->comboHost->currentText()).arg(ui->spinPort->value());
        ui->labelServerStatus->setText(QStringLiteral("状态: 运行中 (%1)").arg(addr));
        statusBar()->showMessage(QStringLiteral("正在监听 %1").arg(addr));
    }
    else {
        ui->labelServerStatus->setText(QStringLiteral("状态: 已停止"));
        statusBar()->showMessage(QStringLiteral("服务端就绪，等待启动"));
    }
}
