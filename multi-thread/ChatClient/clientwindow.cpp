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

#include "chatprotocol.h"
#include "ui_clientwindow.h"

ClientWindow::ClientWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::ClientWindow) {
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

    updateConnectionUi(false);
}

ClientWindow::~ClientWindow() {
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
    setLoginStatus(QStringLiteral("参数校验通过，准备连接 %1:%2").arg(host).arg(ui->spinServerPort->value()), false);
    updateConnectionUi(true);
    appendChatLine(QStringLiteral("[调试] 已进入聊天页面原型，当前用户: %1").arg(m_username));
}

void ClientWindow::onDisconnectClicked() {
    updateConnectionUi(false);
    setLoginStatus(QStringLiteral("已断开与聊天室的连接"), false);
}

void ClientWindow::onSendClicked() {
    const QString text = ui->editMessage->text().trimmed();
    if (text.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("消息内容不能为空"), 2500);
        return;
    }
    const QString target = ui->comboTarget->currentText();
    appendChatLine(QStringLiteral("[%1 -> %2] %3").arg(m_username, target, text));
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

void ClientWindow::appendChatLine(const QString& line) {
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    ui->editChatHistory->appendPlainText(QStringLiteral("[%1] %2").arg(timestamp, line));
}

void ClientWindow::setLoginStatus(const QString& text, bool isError) {
    ui->labelLoginStatus->setText(text);
    ui->labelLoginStatus->setStyleSheet(isError ? QStringLiteral("color: #dc2626;") : QStringLiteral("color: #2563eb;"));
    statusBar()->showMessage(text);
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
