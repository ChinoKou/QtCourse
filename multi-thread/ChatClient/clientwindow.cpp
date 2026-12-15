#include "clientwindow.h"

#include <QComboBox>
#include <QDateTime>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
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

    connect(m_client, &ChatClient::connected, this, &ClientWindow::onSocketConnected);
    connect(m_client, &ChatClient::disconnected, this, &ClientWindow::onSocketDisconnected);
    connect(m_client, &ChatClient::frameReceived, this, &ClientWindow::onFrameReceived);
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
    setLoginStatus(QStringLiteral("正在连接 %1:%2...").arg(host).arg(ui->spinServerPort->value()), false);
    m_client->connectToServer(host, static_cast<quint16>(ui->spinServerPort->value()));
}

void ClientWindow::onDisconnectClicked() {
    m_client->disconnectFromServer();
    updateConnectionUi(false);
    setConnectingBusy(false);
    setLoginStatus(QStringLiteral("已主动断开连接"), false);
}

void ClientWindow::onSendClicked() {
    const QString text = ui->editMessage->text().trimmed();
    if (text.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("消息内容不能为空"), 2500);
        return;
    }
    const QByteArray raw = QStringLiteral("%1: %2").arg(m_username, text).toUtf8();
    if (!m_client->sendFrame(raw)) {
        statusBar()->showMessage(QStringLiteral("发送失败，尚未连接到服务器"), 3000);
        return;
    }
    ui->editMessage->clear();
}

void ClientWindow::onUserListItemClicked(QListWidgetItem* item) {
    if (!item) {
        return;
    }
    const QString user = item->text();
    if (user == m_username) {
        ui->comboTarget->setCurrentIndex(0);
        return;
    }
    const int idx = ui->comboTarget->findText(user);
    if (idx >= 0) {
        ui->comboTarget->setCurrentIndex(idx);
    }
}

void ClientWindow::onSocketConnected() {
    setConnectingBusy(false);
    updateConnectionUi(true);
    ui->editChatHistory->clear();
    appendChatLine(QStringLiteral("[系统] 已成功连接服务器，开始基础文本通讯"));
    m_client->sendFrame(QStringLiteral("%1 加入基础通讯测试").arg(m_username).toUtf8());
}

void ClientWindow::onSocketDisconnected(bool expected) {
    setConnectingBusy(false);
    updateConnectionUi(false);
    if (!expected) {
        setLoginStatus(QStringLiteral("与服务器的连接已断开"), true);
    }
}

void ClientWindow::onFrameReceived(const QByteArray& frame) {
    appendChatLine(QString::fromUtf8(frame));
}

void ClientWindow::onConnectionError(const QString& errorMessage) {
    setConnectingBusy(false);
    if (ui->stackedPages->currentWidget() == ui->pageChat) {
        updateConnectionUi(false);
    }
    setLoginStatus(QStringLiteral("连接异常: %1").arg(errorMessage), true);
}

void ClientWindow::appendChatLine(const QString& line) {
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    ui->editChatHistory->appendPlainText(QStringLiteral("[%1] %2").arg(timestamp, line));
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
        ui->labelConnectionInfo->setText(QStringLiteral("未连接"));
        statusBar()->showMessage(QStringLiteral("未连接到服务器"));
    }
}
