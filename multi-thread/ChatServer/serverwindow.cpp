#include "serverwindow.h"

#include <QDateTime>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>

#include "chatprotocol.h"
#include "ui_serverwindow.h"

ServerWindow::ServerWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::ServerWindow) {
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

    updateServerRunningUi(false);
    appendLog(QStringLiteral("INFO"), QStringLiteral("服务端界面初始化完成，默认端口 %1").arg(ChatProtocol::DEFAULT_PORT));
}

ServerWindow::~ServerWindow() {
    delete ui;
}

void ServerWindow::onToggleServerClicked() {
    m_running = !m_running;
    updateServerRunningUi(m_running);
    if (m_running) {
        appendLog(QStringLiteral("DEBUG"), QStringLiteral("触发启动服务器槽函数 %1:%2").arg(ui->comboHost->currentText()).arg(ui->spinPort->value()));
    }
    else {
        appendLog(QStringLiteral("DEBUG"), QStringLiteral("触发停止服务器槽函数"));
    }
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
    appendLog(QStringLiteral("NOTICE"), QStringLiteral("待广播系统通知: %1").arg(text));
    ui->editBroadcast->clear();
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
