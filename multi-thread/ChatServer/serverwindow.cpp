#include "serverwindow.h"

#include <QButtonGroup>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QHostAddress>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>

#include "chatprotocol.h"
#include "chatserver.h"
#include "loghighlighter.h"
#include "sessiondelegate.h"
#include "ui_serverwindow.h"

ServerWindow::ServerWindow(QWidget* parent)
    : QMainWindow(parent),
      ui(new Ui::ServerWindow),
      m_server(new ChatServer(this)),
      m_sessionDelegate(new SessionCardDelegate(this)) {
    ui->setupUi(this);
    setWindowIcon(QIcon(QStringLiteral(":/icons/app_server.svg")));
    ui->labelBrandIcon->setPixmap(QIcon(QStringLiteral(":/icons/app_server.svg")).pixmap(30, 30));
    ui->btnThemeToggle->setIcon(QIcon(QStringLiteral(":/icons/theme.svg")));
    ui->btnClearLog->setIcon(QIcon(QStringLiteral(":/icons/clear.svg")));
    ui->btnSendNotice->setIcon(QIcon(QStringLiteral(":/icons/send.svg")));

    ui->spinPort->setValue(ChatProtocol::DEFAULT_PORT);
    ui->splitterBody->setStretchFactor(0, 4);
    ui->splitterBody->setStretchFactor(1, 6);

    ui->listOnlineUsers->setItemDelegate(m_sessionDelegate);
    ui->listOnlineUsers->setSpacing(2);
    m_logHighlighter = new ServerLogHighlighter(ui->editServerLog->document());

    auto* filterGroup = new QButtonGroup(this);
    filterGroup->setExclusive(true);
    filterGroup->addButton(ui->btnFilterAll);
    filterGroup->addButton(ui->btnFilterNet);
    filterGroup->addButton(ui->btnFilterChat);
    filterGroup->addButton(ui->btnFilterWarn);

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
    connect(ui->btnThemeToggle, &QPushButton::clicked, this, &ServerWindow::onThemeToggleClicked);
    connect(ui->btnFilterAll, &QPushButton::clicked, this, &ServerWindow::onLogFilterChanged);
    connect(ui->btnFilterNet, &QPushButton::clicked, this, &ServerWindow::onLogFilterChanged);
    connect(ui->btnFilterChat, &QPushButton::clicked, this, &ServerWindow::onLogFilterChanged);
    connect(ui->btnFilterWarn, &QPushButton::clicked, this, &ServerWindow::onLogFilterChanged);

    connect(m_server, &ChatServer::logMessage, this, &ServerWindow::onServerLogMessage);
    connect(m_server, &ChatServer::sessionsChanged, this, &ServerWindow::onSessionsChanged);
    connect(m_server, &ChatServer::threadStatsChanged, this, &ServerWindow::onThreadStatsChanged);
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &ServerWindow::applyColorScheme);

    applyColorScheme(QGuiApplication::styleHints()->colorScheme());
    updateServerRunningUi(false);
    updateTelemetryCards(0, 0);
    appendLog(QStringLiteral("INFO"), QStringLiteral("服务端初始化完成，默认端口 %1").arg(ChatProtocol::DEFAULT_PORT));
}

ServerWindow::~ServerWindow() {
    m_server->stopServer();
    delete ui;
}

void ServerWindow::applyColorScheme(Qt::ColorScheme scheme) {
    m_isDark = (scheme == Qt::ColorScheme::Dark);
    const QString qssPath = m_isDark ? QStringLiteral(":/themes/pulse-dark.qss") : QStringLiteral(":/themes/pulse-light.qss");
    QFile file(qssPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(file.readAll()));
    }
    ui->btnThemeToggle->setText(m_isDark ? QStringLiteral("浅色模式") : QStringLiteral("深色模式"));
    m_sessionDelegate->setDarkTheme(m_isDark);
    m_logHighlighter->setDarkTheme(m_isDark);
    ui->listOnlineUsers->viewport()->update();
}

void ServerWindow::onThemeToggleClicked() {
    applyColorScheme(m_isDark ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark);
}

void ServerWindow::onLogFilterChanged() {
    if (ui->btnFilterNet->isChecked()) {
        m_activeFilter = QStringLiteral("NET");
    }
    else if (ui->btnFilterChat->isChecked()) {
        m_activeFilter = QStringLiteral("CHAT");
    }
    else if (ui->btnFilterWarn->isChecked()) {
        m_activeFilter = QStringLiteral("WARN");
    }
    else {
        m_activeFilter = QStringLiteral("ALL");
    }
    rebuildLogView();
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
    m_logEntries.clear();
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
    int totalRx = 0;
    int totalTx = 0;
    for (const ClientSessionInfo& s : sessions) {
        totalRx += s.rxCount;
        totalTx += s.txCount;
        const QString namePart = s.username.isEmpty() ? QStringLiteral("未命名#%1").arg(s.clientId) : s.username;
        const QString endpoint = QStringLiteral("%1:%2").arg(s.peerAddress).arg(s.peerPort);
        const QString rowText = QStringLiteral("%1  (%2)  [线程 %3]  收:%4 发:%5")
                                    .arg(namePart, endpoint, s.threadTag)
                                    .arg(s.rxCount)
                                    .arg(s.txCount);
        auto* item = new QListWidgetItem(rowText, ui->listOnlineUsers);
        item->setData(SessionCardDelegate::RoleUsername, namePart);
        item->setData(SessionCardDelegate::RoleEndpoint, endpoint);
        item->setData(SessionCardDelegate::RoleThreadTag, s.threadTag);
        item->setData(SessionCardDelegate::RoleRxCount, s.rxCount);
        item->setData(SessionCardDelegate::RoleTxCount, s.txCount);
        item->setData(SessionCardDelegate::RoleAuthenticated, s.authenticated);
    }
    ui->groupOnlineUsers->setTitle(QStringLiteral("在线客户端 (%1)").arg(sessions.size()));
    ui->labelCardTrafficVal->setText(QStringLiteral("收 %1 · 发 %2").arg(totalRx).arg(totalTx));
}

void ServerWindow::onThreadStatsChanged(int activeWorkers, int poolTasks) {
    updateTelemetryCards(activeWorkers, poolTasks);
}

void ServerWindow::appendLog(const QString& level, const QString& message) {
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    const QString formatted = QStringLiteral("[%1] [%2] %3").arg(timestamp, level, message);
    m_logEntries.append(LogEntry{timestamp, level, formatted});
    if (matchesFilter(level)) {
        ui->editServerLog->appendPlainText(formatted);
    }
}

void ServerWindow::rebuildLogView() {
    ui->editServerLog->clear();
    for (const LogEntry& entry : m_logEntries) {
        if (matchesFilter(entry.level)) {
            ui->editServerLog->appendPlainText(entry.formattedLine);
        }
    }
}

bool ServerWindow::matchesFilter(const QString& level) const {
    if (m_activeFilter == QStringLiteral("ALL")) {
        return true;
    }
    if (m_activeFilter == QStringLiteral("NET")) {
        return level == QStringLiteral("NET") || level == QStringLiteral("JOIN") || level == QStringLiteral("LEAVE");
    }
    if (m_activeFilter == QStringLiteral("CHAT")) {
        return level == QStringLiteral("CHAT") || level == QStringLiteral("PRIVATE") || level == QStringLiteral("NOTICE");
    }
    if (m_activeFilter == QStringLiteral("WARN")) {
        return level == QStringLiteral("WARN") || level == QStringLiteral("ERR");
    }
    return true;
}

void ServerWindow::updateServerRunningUi(bool running) {
    ui->comboHost->setEnabled(!running);
    ui->spinPort->setEnabled(!running);
    ui->btnSendNotice->setEnabled(running);
    ui->editBroadcast->setEnabled(running);
    ui->btnToggleServer->setText(running ? QStringLiteral("停止服务器") : QStringLiteral("启动服务器"));
    ui->btnToggleServer->setIcon(QIcon(running ? QStringLiteral(":/icons/stop.svg") : QStringLiteral(":/icons/play.svg")));
    ui->btnToggleServer->setProperty("running", running);
    ui->btnToggleServer->style()->unpolish(ui->btnToggleServer);
    ui->btnToggleServer->style()->polish(ui->btnToggleServer);

    if (running) {
        const QString addr = QStringLiteral("%1:%2").arg(ui->comboHost->currentText()).arg(ui->spinPort->value());
        ui->labelServerStatus->setText(QStringLiteral("状态: 运行中 (%1)").arg(addr));
        ui->labelServerStatus->setProperty("state", QStringLiteral("ok"));
        statusBar()->showMessage(QStringLiteral("正在监听 %1").arg(addr));
    }
    else {
        ui->labelServerStatus->setText(QStringLiteral("状态: 已停止"));
        ui->labelServerStatus->setProperty("state", QStringLiteral("stopped"));
        statusBar()->showMessage(QStringLiteral("服务端就绪，等待启动"));
    }
    ui->labelServerStatus->style()->unpolish(ui->labelServerStatus);
    ui->labelServerStatus->style()->polish(ui->labelServerStatus);
}

void ServerWindow::updateTelemetryCards(int activeWorkers, int poolTasks) {
    ui->labelCardClientsVal->setText(QStringLiteral("%1 / %2").arg(activeWorkers).arg(ChatProtocol::MAX_CLIENTS));
    ui->labelCardThreadsVal->setText(QStringLiteral("%1 个活跃").arg(activeWorkers));
    ui->labelCardPoolVal->setText(QStringLiteral("%1 次 · %2 线程").arg(poolTasks).arg(m_server->poolMaxThreads()));
}
