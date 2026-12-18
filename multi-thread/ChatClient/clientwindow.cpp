#include "clientwindow.h"

#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>

#include "chatbubbledelegate.h"
#include "chatclient.h"
#include "chatprotocol.h"
#include "memberdelegate.h"
#include "ui_clientwindow.h"

ClientWindow::ClientWindow(QWidget* parent)
    : QMainWindow(parent),
      ui(new Ui::ClientWindow),
      m_client(new ChatClient(this)),
      m_bubbleDelegate(new ChatBubbleDelegate(this)),
      m_memberDelegate(new MemberDelegate(this)) {
    ui->setupUi(this);
    setWindowIcon(QIcon(QStringLiteral(":/icons/app_client.svg")));
    ui->labelChatIcon->setPixmap(QIcon(QStringLiteral(":/icons/app_client.svg")).pixmap(28, 28));
    ui->btnThemeToggle->setIcon(QIcon(QStringLiteral(":/icons/theme.svg")));
    ui->btnLoginThemeToggle->setIcon(QIcon(QStringLiteral(":/icons/theme.svg")));
    ui->btnDisconnect->setIcon(QIcon(QStringLiteral(":/icons/disconnect.svg")));
    ui->btnSend->setIcon(QIcon(QStringLiteral(":/icons/send.svg")));
    ui->btnSelectBroadcast->setIcon(QIcon(QStringLiteral(":/icons/users.svg")));

    ui->spinServerPort->setValue(ChatProtocol::DEFAULT_PORT);
    ui->splitterChat->setStretchFactor(0, 3);
    ui->splitterChat->setStretchFactor(1, 7);

    ui->listChatMessages->setItemDelegate(m_bubbleDelegate);
    ui->listChatMessages->setSpacing(2);
    ui->listUsers->setItemDelegate(m_memberDelegate);
    ui->listUsers->setSpacing(3);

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
    connect(ui->btnThemeToggle, &QPushButton::clicked, this, &ClientWindow::onThemeToggleClicked);
    connect(ui->btnLoginThemeToggle, &QPushButton::clicked, this, &ClientWindow::onThemeToggleClicked);
    connect(ui->btnSelectBroadcast, &QPushButton::clicked, this, &ClientWindow::onSelectBroadcastClicked);
    connect(ui->comboTarget, &QComboBox::currentIndexChanged, this, &ClientWindow::onTargetComboChanged);
    connect(ui->btnHostLocal, &QPushButton::clicked, this, [this]() {
        ui->editServerHost->setText(QStringLiteral("127.0.0.1"));
        ui->spinServerPort->setValue(ChatProtocol::DEFAULT_PORT);
    });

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
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &ClientWindow::applyColorScheme);

    applyColorScheme(QGuiApplication::styleHints()->colorScheme());
    updateConnectionUi(false);
    updateTargetModeUi();
}

ClientWindow::~ClientWindow() {
    m_client->disconnectFromServer();
    delete ui;
}

void ClientWindow::applyColorScheme(Qt::ColorScheme scheme) {
    m_isDark = (scheme == Qt::ColorScheme::Dark);
    const QString qssPath = m_isDark ? QStringLiteral(":/themes/pulse-dark.qss") : QStringLiteral(":/themes/pulse-light.qss");
    QFile file(qssPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(file.readAll()));
    }
    const QString toggleText = m_isDark ? QStringLiteral("浅色模式") : QStringLiteral("深色模式");
    ui->btnThemeToggle->setText(toggleText);
    ui->btnLoginThemeToggle->setText(toggleText);
    m_bubbleDelegate->setDarkTheme(m_isDark);
    m_memberDelegate->setDarkTheme(m_isDark);
    ui->listChatMessages->viewport()->update();
    ui->listUsers->viewport()->update();
}

void ClientWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (ui->listChatMessages) {
        ui->listChatMessages->doItemsLayout();
    }
}

void ClientWindow::onThemeToggleClicked() {
    applyColorScheme(m_isDark ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark);
}

void ClientWindow::onSelectBroadcastClicked() {
    const QSignalBlocker listBlocker(ui->listUsers);
    ui->listUsers->clearSelection();
    ui->listUsers->setCurrentRow(-1);
    ui->comboTarget->setCurrentIndex(0);
    updateTargetModeUi();
}

void ClientWindow::onTargetComboChanged(int index) {
    const QSignalBlocker listBlocker(ui->listUsers);
    if (index <= 0) {
        ui->listUsers->clearSelection();
        ui->listUsers->setCurrentRow(-1);
    }
    else {
        const QString targetUser = ui->comboTarget->currentText();
        for (int row = 0; row < ui->listUsers->count(); ++row) {
            QListWidgetItem* item = ui->listUsers->item(row);
            if (item && item->data(MemberDelegate::RoleUsername).toString() == targetUser) {
                ui->listUsers->setCurrentItem(item);
                item->setSelected(true);
                break;
            }
        }
    }
    updateTargetModeUi();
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
    const QString user = item->data(MemberDelegate::RoleUsername).toString();
    if (user.isEmpty() || user == m_username) {
        ui->comboTarget->setCurrentIndex(0);
        updateTargetModeUi();
        return;
    }
    const int idx = ui->comboTarget->findText(user);
    if (idx >= 0) {
        ui->comboTarget->setCurrentIndex(idx);
        updateTargetModeUi();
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
    ui->listChatMessages->clear();
    updateConnectionUi(true);
    refreshOnlineUsers(users);
    const QString ts = ChatProtocol::currentTimeText();
    addBubbleMessage(ChatBubbleDelegate::KindSystem,
                     QString(),
                     QString(),
                     QStringLiteral("欢迎 %1 加入聊天室，当前在线 %2 人").arg(username).arg(users.size()),
                     ts,
                     false,
                     QStringLiteral("[%1] [系统] 欢迎 %2 加入聊天室，当前在线 %3 人").arg(ts, username).arg(users.size()));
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
    const bool isMine = (sender == m_username);
    const QString displaySender = isMine ? QStringLiteral("%1 (我)").arg(sender) : sender;
    addBubbleMessage(ChatBubbleDelegate::KindBroadcast,
                     sender,
                     QString(),
                     text,
                     timestamp,
                     isMine,
                     QStringLiteral("[%1] %2: %3").arg(timestamp, displaySender, text));
}

void ClientWindow::onPrivateChatReceived(const QString& sender, const QString& target, const QString& text, const QString& timestamp) {
    const bool isMine = (sender == m_username);
    const QString accessible = isMine
                                   ? QStringLiteral("[%1] [私聊 -> %2] 我: %3").arg(timestamp, target, text)
                                   : QStringLiteral("[%1] [私聊来自 %2] %3").arg(timestamp, sender, text);
    addBubbleMessage(ChatBubbleDelegate::KindPrivate,
                     sender,
                     target,
                     text,
                     timestamp,
                     isMine,
                     accessible);
}

void ClientWindow::onUserJoined(const QString& username, const QStringList& users, const QString& timestamp) {
    refreshOnlineUsers(users);
    addBubbleMessage(ChatBubbleDelegate::KindSystem,
                     QString(),
                     QString(),
                     QStringLiteral("%1 加入了聊天室 (在线 %2 人)").arg(username).arg(users.size()),
                     timestamp,
                     false,
                     QStringLiteral("[%1] [系统] %2 加入了聊天室 (在线 %3 人)").arg(timestamp, username).arg(users.size()));
}

void ClientWindow::onUserLeft(const QString& username, const QStringList& users, const QString& timestamp) {
    refreshOnlineUsers(users);
    addBubbleMessage(ChatBubbleDelegate::KindSystem,
                     QString(),
                     QString(),
                     QStringLiteral("%1 离开了聊天室 (在线 %2 人)").arg(username).arg(users.size()),
                     timestamp,
                     false,
                     QStringLiteral("[%1] [系统] %2 离开了聊天室 (在线 %3 人)").arg(timestamp, username).arg(users.size()));
}

void ClientWindow::onSystemReceived(const QString& text, const QString& timestamp) {
    addBubbleMessage(ChatBubbleDelegate::KindSystem,
                     QString(),
                     QString(),
                     QStringLiteral("系统公告: %1").arg(text),
                     timestamp,
                     false,
                     QStringLiteral("[%1] [服务器通知] %2").arg(timestamp, text));
}

void ClientWindow::onServerErrorReceived(const QString& message) {
    const QString ts = ChatProtocol::currentTimeText();
    addBubbleMessage(ChatBubbleDelegate::KindError,
                     QString(),
                     QString(),
                     message,
                     ts,
                     false,
                     QStringLiteral("[%1] [提示] %2").arg(ts, message));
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
    const QSignalBlocker comboBlocker(ui->comboTarget);
    const QString prevTarget = ui->comboTarget->currentText();
    ui->listUsers->clear();
    ui->comboTarget->clear();
    ui->comboTarget->addItem(QStringLiteral("所有人 (广播)"));

    for (const QString& user : users) {
        const bool isSelf = (user == m_username);
        const QString displayName = isSelf ? QStringLiteral("%1 (我)").arg(user) : user;
        auto* item = new QListWidgetItem(displayName, ui->listUsers);
        item->setData(MemberDelegate::RoleUsername, user);
        item->setData(MemberDelegate::RoleIsSelf, isSelf);
        if (!isSelf) {
            ui->comboTarget->addItem(user);
        }
    }

    const int restoreIdx = ui->comboTarget->findText(prevTarget);
    ui->comboTarget->setCurrentIndex(restoreIdx >= 0 ? restoreIdx : 0);
    if (restoreIdx > 0) {
        for (int row = 0; row < ui->listUsers->count(); ++row) {
            QListWidgetItem* item = ui->listUsers->item(row);
            if (item && item->data(MemberDelegate::RoleUsername).toString() == prevTarget) {
                ui->listUsers->setCurrentItem(item);
                item->setSelected(true);
                break;
            }
        }
    }
    ui->groupOnline->setTitle(QStringLiteral("在线成员 (%1)").arg(users.size()));
    updateTargetModeUi();
}

void ClientWindow::addBubbleMessage(int kind,
                                    const QString& sender,
                                    const QString& target,
                                    const QString& text,
                                    const QString& timestamp,
                                    bool isMine,
                                    const QString& accessibleText) {
    auto* item = new QListWidgetItem(accessibleText, ui->listChatMessages);
    item->setData(ChatBubbleDelegate::RoleKind, kind);
    item->setData(ChatBubbleDelegate::RoleSender, sender);
    item->setData(ChatBubbleDelegate::RoleTarget, target);
    item->setData(ChatBubbleDelegate::RoleText, text);
    item->setData(ChatBubbleDelegate::RoleTimestamp, timestamp);
    item->setData(ChatBubbleDelegate::RoleIsMine, isMine);
    ui->listChatMessages->scrollToBottom();
}

void ClientWindow::updateTargetModeUi() {
    const bool isPrivate = (ui->comboTarget->currentIndex() > 0);
    ui->btnSelectBroadcast->setChecked(!isPrivate);
    if (isPrivate) {
        const QString target = ui->comboTarget->currentText();
        ui->labelModePill->setText(QStringLiteral("私聊 -> %1").arg(target));
        ui->labelModePill->setProperty("mode", QStringLiteral("private"));
        ui->editMessage->setPlaceholderText(QStringLiteral("发送私密消息给 %1...").arg(target));
    }
    else {
        ui->labelModePill->setText(QStringLiteral("广播模式"));
        ui->labelModePill->setProperty("mode", QStringLiteral("broadcast"));
        ui->editMessage->setPlaceholderText(QStringLiteral("发送广播消息给聊天室全体成员..."));
    }
    ui->labelModePill->style()->unpolish(ui->labelModePill);
    ui->labelModePill->style()->polish(ui->labelModePill);
}

void ClientWindow::setLoginStatus(const QString& text, bool isError) {
    ui->labelLoginStatus->setText(text);
    ui->labelLoginStatus->setProperty("state", isError ? QStringLiteral("error") : QStringLiteral("info"));
    ui->labelLoginStatus->style()->unpolish(ui->labelLoginStatus);
    ui->labelLoginStatus->style()->polish(ui->labelLoginStatus);
    statusBar()->showMessage(text);
}

void ClientWindow::setConnectingBusy(bool busy) {
    ui->btnConnect->setEnabled(!busy);
    ui->editServerHost->setEnabled(!busy);
    ui->spinServerPort->setEnabled(!busy);
    ui->editUsername->setEnabled(!busy);
    ui->btnHostLocal->setEnabled(!busy);
}

void ClientWindow::updateConnectionUi(bool connected) {
    ui->stackedPages->setCurrentWidget(connected ? ui->pageChat : ui->pageLogin);
    if (connected) {
        const QString endpoint = QStringLiteral("%1:%2").arg(ui->editServerHost->text().trimmed()).arg(ui->spinServerPort->value());
        ui->labelUserPill->setText(m_username);
        ui->labelConnectionInfo->setText(QStringLiteral("已连接服务器 %1").arg(endpoint));
        statusBar()->showMessage(QStringLiteral("已连接 %1").arg(endpoint));
        ui->editMessage->setFocus();
    }
    else {
        ui->listUsers->clear();
        ui->groupOnline->setTitle(QStringLiteral("在线成员 (0)"));
        ui->labelUserPill->setText(QStringLiteral("未登录"));
        ui->labelConnectionInfo->setText(QStringLiteral("未连接"));
        statusBar()->showMessage(QStringLiteral("未连接到服务器"));
    }
}
