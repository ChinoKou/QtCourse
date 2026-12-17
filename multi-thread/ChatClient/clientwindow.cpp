#include "clientwindow.h"

#include <QComboBox>
#include <QDateTime>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>

#include "chatclient.h"
#include "chatprotocol.h"
#include "ui_clientwindow.h"

ClientWindow::ClientWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::ClientWindow), m_client(new ChatClient(this)) {
    ui->setupUi(this);
    ui->spinServerPort->setValue(ChatProtocol::DEFAULT_PORT);
    ui->splitterChat->setStretchFactor(0, 3);
    ui->splitterChat->setStretchFactor(1, 1);

    const QString authorInfo = QStringLiteral("%1  %2  %3")
                                   .arg(ChatProtocol::revealSecret("hOzkktyE"),
                                        ChatProtocol::revealSecret("X0VeQF0cQFpLVVVUXw=="),
                                        ChatProtocol::revealSecret("hcjDkNKbkd/XgsnvWZLj2Q=="));
    m_authorLabel = new QLabel(authorInfo, this);
    m_authorLabel->setObjectName(QStringLiteral("labelAuthorStatus"));
    statusBar()->addPermanentWidget(m_authorLabel);

    connect(ui->btnConnect, &QPushButton::clicked, this, &ClientWindow::onConnectClicked);
    connect(ui->editUsername, &QLineEdit::returnPressed, this, &ClientWindow::onConnectClicked);
    connect(ui->btnDisconnect, &QPushButton::clicked, this, &ClientWindow::onDisconnectClicked);
    connect(ui->btnSend, &QPushButton::clicked, this, &ClientWindow::onSendClicked);
    connect(ui->editMessage, &QLineEdit::returnPressed, this, &ClientWindow::onSendClicked);
    connect(ui->listUsers, &QListWidget::itemClicked, this, &ClientWindow::onUserListItemClicked);
    connect(ui->listUsers, &QListWidget::currentItemChanged, this, &ClientWindow::onCurrentUserItemChanged);
    connect(ui->listUsers, &QListWidget::itemSelectionChanged, this, &ClientWindow::onUserSelectionChanged);

    connect(m_client, &ChatClient::loginSucceeded, this, &ClientWindow::onLoginSucceeded);
    connect(m_client, &ChatClient::loginFailed, this, &ClientWindow::onLoginFailed);
    connect(m_client, &ChatClient::disconnected, this, &ClientWindow::onSocketDisconnected);
    connect(m_client, &ChatClient::chatReceived, this, &ClientWindow::onChatReceived);
    connect(m_client, &ChatClient::privateChatReceived, this, &ClientWindow::onPrivateChatReceived);
    connect(m_client, &ChatClient::userJoined, this, &ClientWindow::onUserJoined);
    connect(m_client, &ChatClient::userLeft, this, &ClientWindow::onUserLeft);
    connect(m_client, &ChatClient::systemReceived, this, &ClientWindow::onSystemReceived);
    connect(m_client, &ChatClient::serverErrorReceived, this, &ClientWindow::onServerErrorReceived);
    connect(m_client, &ChatClient::connectionError, this, &ClientWindow::onConnectionError);

    updateConnectionUi(false);
}

ClientWindow::~ClientWindow() {
    m_client->disconnectFromServer();
    delete ui;
}

void ClientWindow::onConnectClicked() {
    const QString host = ui->editServerHost->text().trimmed();
    const QString nickname = ui->editUsername->text().trimmed();
    if (host.isEmpty()) {
        setLoginStatus(QStringLiteral("服务器地址不能为空"), true);
        return;
    }
    if (nickname.isEmpty()) {
        setLoginStatus(QStringLiteral("用户昵称不能为空"), true);
        return;
    }

    m_username = nickname;
    setConnectingBusy(true);
    setLoginStatus(QStringLiteral("正在连接 %1:%2 并校验昵称...").arg(host).arg(ui->spinServerPort->value()), false);
    m_client->connectToServer(host, static_cast<quint16>(ui->spinServerPort->value()), nickname);
}

void ClientWindow::onDisconnectClicked() {
    m_client->disconnectFromServer();
    updateConnectionUi(false);
    setConnectingBusy(false);
    setLoginStatus(QStringLiteral("已主动退出聊天室"), false);
}

void ClientWindow::onSendClicked() {
    const QString text = ui->editMessage->text().trimmed();
    if (text.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("消息内容不能为空"), 2500);
        return;
    }
    const bool sent = (ui->comboTarget->currentIndex() <= 0)
                          ? m_client->sendBroadcastChat(text)
                          : m_client->sendPrivateChat(ui->comboTarget->currentText(), text);
    if (!sent) {
        statusBar()->showMessage(QStringLiteral("发送失败，尚未连接到服务器"), 3000);
        return;
    }
    ui->editMessage->clear();
}

void ClientWindow::onUserListItemClicked(QListWidgetItem* item) {
    if (!item) {
        return;
    }
    const QString user = item->data(Qt::UserRole).toString();
    if (user.isEmpty() || user == m_username) {
        ui->comboTarget->setCurrentIndex(0);
        return;
    }
    const int idx = ui->comboTarget->findText(user);
    if (idx >= 0) {
        ui->comboTarget->setCurrentIndex(idx);
    }
}

void ClientWindow::onCurrentUserItemChanged(QListWidgetItem* current, QListWidgetItem* previous) {
    Q_UNUSED(previous);
    onUserListItemClicked(current);
}

void ClientWindow::onUserSelectionChanged() {
    const QList<QListWidgetItem*> selected = ui->listUsers->selectedItems();
    if (!selected.isEmpty()) {
        onUserListItemClicked(selected.first());
    }
}

void ClientWindow::onLoginSucceeded(const QString& username, const QStringList& users) {
    m_username = username;
    setConnectingBusy(false);
    ui->editChatHistory->clear();
    updateConnectionUi(true);
    refreshOnlineUsers(users);
    appendChatLine(QStringLiteral("[%1] [系统] 欢迎 %2 加入聊天室，当前在线 %3 人").arg(ChatProtocol::currentTimeText(), username).arg(users.size()));
}

void ClientWindow::onLoginFailed(const QString& errorMessage) {
    setConnectingBusy(false);
    updateConnectionUi(false);
    setLoginStatus(errorMessage, true);
}

void ClientWindow::onSocketDisconnected(bool expected) {
    setConnectingBusy(false);
    updateConnectionUi(false);
    if (!expected) {
        setLoginStatus(QStringLiteral("服务器已断开连接"), true);
    }
}

void ClientWindow::onChatReceived(const QString& sender, const QString& text, const QString& timestamp) {
    const QString displaySender = (sender == m_username) ? QStringLiteral("%1 (我)").arg(sender) : sender;
    appendChatLine(QStringLiteral("[%1] %2: %3").arg(timestamp, displaySender, text));
}

void ClientWindow::onPrivateChatReceived(const QString& sender, const QString& target, const QString& text, const QString& timestamp) {
    if (sender == m_username) {
        appendChatLine(QStringLiteral("[%1] [私聊 -> %2] 我: %3").arg(timestamp, target, text));
    }
    else {
        appendChatLine(QStringLiteral("[%1] [私聊来自 %2] %3").arg(timestamp, sender, text));
    }
}

void ClientWindow::onUserJoined(const QString& username, const QStringList& users, const QString& timestamp) {
    refreshOnlineUsers(users);
    appendChatLine(QStringLiteral("[%1] [系统] %2 加入了聊天室 (在线 %3 人)").arg(timestamp, username).arg(users.size()));
}

void ClientWindow::onUserLeft(const QString& username, const QStringList& users, const QString& timestamp) {
    refreshOnlineUsers(users);
    appendChatLine(QStringLiteral("[%1] [系统] %2 离开了聊天室 (在线 %3 人)").arg(timestamp, username).arg(users.size()));
}

void ClientWindow::onSystemReceived(const QString& text, const QString& timestamp) {
    appendChatLine(QStringLiteral("[%1] [服务器通知] %2").arg(timestamp, text));
}

void ClientWindow::onServerErrorReceived(const QString& message) {
    appendChatLine(QStringLiteral("[%1] [提示] %2").arg(ChatProtocol::currentTimeText(), message));
    statusBar()->showMessage(message, 4000);
}

void ClientWindow::onConnectionError(const QString& errorMessage) {
    setConnectingBusy(false);
    if (ui->stackedPages->currentWidget() == ui->pageChat) {
        updateConnectionUi(false);
    }
    setLoginStatus(QStringLiteral("连接异常: %1").arg(errorMessage), true);
}

void ClientWindow::refreshOnlineUsers(const QStringList& users) {
    const QSignalBlocker listBlocker(ui->listUsers);
    const QString prevTarget = ui->comboTarget->currentText();
    ui->listUsers->clear();
    ui->comboTarget->clear();
    ui->comboTarget->addItem(QStringLiteral("所有人 (广播)"));

    for (const QString& user : users) {
        const QString displayName = (user == m_username) ? QStringLiteral("%1 (我)").arg(user) : user;
        auto* item = new QListWidgetItem(displayName, ui->listUsers);
        item->setData(Qt::UserRole, user);
        if (user != m_username) {
            ui->comboTarget->addItem(user);
        }
    }

    const int restoreIdx = ui->comboTarget->findText(prevTarget);
    ui->comboTarget->setCurrentIndex(restoreIdx >= 0 ? restoreIdx : 0);
    ui->groupOnline->setTitle(QStringLiteral("在线成员 (%1)").arg(users.size()));
}

void ClientWindow::appendChatLine(const QString& line) {
    ui->editChatHistory->appendPlainText(line);
}

void ClientWindow::setLoginStatus(const QString& text, bool isError) {
    ui->labelLoginStatus->setText(text);
    ui->labelLoginStatus->setStyleSheet(isError ? QStringLiteral("color: #dc2626;") : QStringLiteral("color: #2563eb;"));
    statusBar()->showMessage(text);
}

void ClientWindow::setConnectingBusy(bool busy) {
    ui->btnConnect->setEnabled(!busy);
    ui->editServerHost->setEnabled(!busy);
    ui->spinServerPort->setEnabled(!busy);
    ui->editUsername->setEnabled(!busy);
}

void ClientWindow::updateConnectionUi(bool connected) {
    ui->stackedPages->setCurrentWidget(connected ? ui->pageChat : ui->pageLogin);
    if (connected) {
        const QString endpoint = QStringLiteral("%1:%2").arg(ui->editServerHost->text().trimmed()).arg(ui->spinServerPort->value());
        ui->labelConnectionInfo->setText(QStringLiteral("当前用户: %1  |  服务器: %2").arg(m_username, endpoint));
        statusBar()->showMessage(QStringLiteral("已连接 %1").arg(endpoint));
        ui->editMessage->setFocus();
    }
    else {
        ui->listUsers->clear();
        ui->groupOnline->setTitle(QStringLiteral("在线成员 (0)"));
        ui->labelConnectionInfo->setText(QStringLiteral("未连接"));
        statusBar()->showMessage(QStringLiteral("未连接到服务器"));
    }
}
