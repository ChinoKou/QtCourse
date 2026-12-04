#include "masterview.h"

#include <QByteArray>
#include <QLabel>
#include <QStatusBar>

#include "loginview.h"
#include "ui_masterview.h"

MasterView::MasterView(QWidget* parent) : QMainWindow(parent), ui(new Ui::MasterView) {
    ui->setupUi(this);
    m_authorLabel = new QLabel(QString("%1  %2").arg(revealSecret("mO37l9nY"), revealSecret("Q0RBRVhAQEFIXEVEQQ==")), this);
    statusBar()->addPermanentWidget(m_authorLabel);

    auto* loginView = new LoginView(this);
    ui->stackedWidget->addWidget(loginView);
    ui->stackedWidget->setCurrentWidget(loginView);
    ui->labelTitle->setText(loginView->windowTitle());
}

MasterView::~MasterView() {
    delete ui;
}

QString MasterView::revealSecret(const char* encoded) {
    QByteArray raw = QByteArray::fromBase64(encoded);
    const QByteArray key("qtsql");
    for (int i = 0; i < raw.size(); ++i) {
        raw[i] = static_cast<char>(raw.at(i) ^ key.at(i % key.size()));
    }
    return QString::fromUtf8(raw);
}
