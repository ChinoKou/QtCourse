#include "clientwindow.h"

#include <QLabel>
#include <QStatusBar>

#include "chatprotocol.h"
#include "ui_clientwindow.h"

ClientWindow::ClientWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::ClientWindow) {
    ui->setupUi(this);
    ui->spinServerPort->setValue(ChatProtocol::DEFAULT_PORT);
    ui->stackedPages->setCurrentWidget(ui->pageLogin);
    const QString authorInfo = QStringLiteral("%1  %2  %3")
                                   .arg(ChatProtocol::revealSecret("hOzkktyE"),
                                        ChatProtocol::revealSecret("X0VeQF0cQFpLVVVUXw=="),
                                        ChatProtocol::revealSecret("hcjDkNKbkd/XgsnvWZLj2Q=="));
    m_authorLabel = new QLabel(authorInfo, this);
    m_authorLabel->setObjectName(QStringLiteral("labelAuthorStatus"));
    statusBar()->addPermanentWidget(m_authorLabel);
    statusBar()->showMessage(QStringLiteral("未连接到服务器"));
}

ClientWindow::~ClientWindow() {
    delete ui;
}
