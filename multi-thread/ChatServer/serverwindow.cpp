#include "serverwindow.h"

#include <QLabel>
#include <QStatusBar>

#include "chatprotocol.h"
#include "ui_serverwindow.h"

ServerWindow::ServerWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::ServerWindow) {
    ui->setupUi(this);
    ui->spinPort->setValue(ChatProtocol::DEFAULT_PORT);
    const QString authorInfo = QStringLiteral("%1  %2  %3")
                                   .arg(ChatProtocol::revealSecret("hOzkktyE"),
                                        ChatProtocol::revealSecret("X0VeQF0cQFpLVVVUXw=="),
                                        ChatProtocol::revealSecret("hcjDkNKbkd/XgsnvWZLj2Q=="));
    m_authorLabel = new QLabel(authorInfo, this);
    m_authorLabel->setObjectName(QStringLiteral("labelAuthorStatus"));
    statusBar()->addPermanentWidget(m_authorLabel);
    statusBar()->showMessage(QStringLiteral("服务端就绪，等待启动"));
}

ServerWindow::~ServerWindow() {
    delete ui;
}
