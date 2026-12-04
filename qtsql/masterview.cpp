#include "masterview.h"

#include <QAction>
#include <QByteArray>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>

#include "departmentview.h"
#include "doctorview.h"
#include "historyview.h"
#include "idatabase.h"
#include "loginview.h"
#include "patienteditview.h"
#include "patientview.h"
#include "ui_masterview.h"
#include "welcomeview.h"

MasterView::MasterView(const QString& dbPath, QWidget* parent) : QMainWindow(parent), ui(new Ui::MasterView) {
    ui->setupUi(this);
    initToolBar();

    m_dbStatusLabel = new QLabel(this);
    m_dbStatusLabel->setObjectName(QStringLiteral("labelDbStatus"));
    m_dbStatusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_dbStatusLabel->setMinimumWidth(120);
    statusBar()->addWidget(m_dbStatusLabel, 1);

    m_authorLabel = new QLabel(QString("%1  %2").arg(revealSecret("mO37l9nY"), revealSecret("Q0RBRVhAQEFIXEVEQQ==")), this);
    statusBar()->addPermanentWidget(m_authorLabel);

    connect(ui->btnBack, &QPushButton::clicked, this, &MasterView::goPreviousView);
    connect(ui->btnLogout, &QPushButton::clicked, this, &MasterView::goLoginView);
    connect(ui->stackedWidget, &QStackedWidget::currentChanged, this, &MasterView::onStackedWidgetCurrentChanged);

    goLoginView();
    QTimer::singleShot(0, this, [this, dbPath]() { initDatabaseConnection(dbPath); });
}

MasterView::~MasterView() {
    delete ui;
}

void MasterView::initToolBar() {
    m_toolBar = new QToolBar(QStringLiteral("导航工具栏"), this);
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    addToolBar(Qt::TopToolBarArea, m_toolBar);

    m_actBack = m_toolBar->addAction(QStringLiteral("返回上一页"));
    m_actBack->setObjectName(QStringLiteral("actBack"));
    connect(m_actBack, &QAction::triggered, this, &MasterView::goPreviousView);

    m_toolBar->addSeparator();

    m_navLabel = new QLabel(QStringLiteral("当前位置：登录"), this);
    m_navLabel->setObjectName(QStringLiteral("labelToolBarNav"));
    m_toolBar->addWidget(m_navLabel);

    auto* spacer = new QWidget(this);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolBar->addWidget(spacer);

    m_userBadgeLabel = new QLabel(QStringLiteral("未登录"), this);
    m_userBadgeLabel->setObjectName(QStringLiteral("labelToolBarUser"));
    m_toolBar->addWidget(m_userBadgeLabel);

    m_toolBar->addSeparator();

    m_actLogout = m_toolBar->addAction(QStringLiteral("退出登录"));
    m_actLogout->setObjectName(QStringLiteral("actLogout"));
    connect(m_actLogout, &QAction::triggered, this, &MasterView::goLoginView);
}

void MasterView::initDatabaseConnection(const QString& dbPath) {
    QString errMsg;
    if (!IDatabase::getInstance().initDatabase(dbPath, &errMsg)) {
        m_dbStatusLabel->setText(QStringLiteral("数据库未连接：连接失败"));
        m_dbStatusLabel->setToolTip(errMsg);
        QMessageBox::critical(this, QStringLiteral("数据库连接失败"), errMsg);
        return;
    }
    m_dbStatusLabel->setText(QStringLiteral("数据库已连接：%1").arg(IDatabase::getInstance().databasePath()));
    m_dbStatusLabel->setToolTip(IDatabase::getInstance().databasePath());
}

void MasterView::goLoginView() {
    IDatabase::getInstance().logoutUser();
    while (ui->stackedWidget->count() > 0) {
        QWidget* widget = ui->stackedWidget->widget(0);
        ui->stackedWidget->removeWidget(widget);
        widget->deleteLater();
    }
    m_welcomeView = nullptr;
    m_patientView = nullptr;
    m_patientEditView = nullptr;
    m_departmentView = nullptr;
    m_doctorView = nullptr;
    m_historyView = nullptr;

    m_loginView = new LoginView(this);
    connect(m_loginView, &LoginView::loginSuccess, this, &MasterView::goWelcomeView);
    pushWidgetToStackView(m_loginView);
    m_userBadgeLabel->setText(QStringLiteral("未登录"));
}

void MasterView::goWelcomeView() {
    m_welcomeView = new WelcomeView(this);
    connect(m_welcomeView, &WelcomeView::goDepartmentView, this, &MasterView::goDepartmentView);
    connect(m_welcomeView, &WelcomeView::goDoctorView, this, &MasterView::goDoctorView);
    connect(m_welcomeView, &WelcomeView::goPatientView, this, &MasterView::goPatientView);
    connect(m_welcomeView, &WelcomeView::goHistoryView, this, &MasterView::goHistoryView);
    pushWidgetToStackView(m_welcomeView);
    const QString fullName = IDatabase::getInstance().currentUserFullName();
    m_userBadgeLabel->setText(fullName.isEmpty() ? QStringLiteral("操作员：已登录") : QStringLiteral("操作员：%1").arg(fullName));
}

void MasterView::goPatientView() {
    m_patientView = new PatientView(this);
    connect(m_patientView, &PatientView::goPatientEditView, this, &MasterView::goPatientEditView);
    pushWidgetToStackView(m_patientView);
}

void MasterView::goPatientEditView(int rowNo) {
    int targetRow = rowNo;
    const bool isNew = (rowNo < 0);
    if (isNew) {
        targetRow = IDatabase::getInstance().addNewPatient();
        if (targetRow < 0) {
            QMessageBox::critical(this, QStringLiteral("新增失败"), IDatabase::getInstance().lastError());
            return;
        }
    }
    m_patientEditView = new PatientEditView(targetRow, isNew, this);
    connect(m_patientEditView, &PatientEditView::goPreviousView, this, &MasterView::goPreviousView);
    pushWidgetToStackView(m_patientEditView);
}

void MasterView::goDepartmentView() {
    m_departmentView = new DepartmentView(this);
    pushWidgetToStackView(m_departmentView);
}

void MasterView::goDoctorView() {
    m_doctorView = new DoctorView(this);
    pushWidgetToStackView(m_doctorView);
}

void MasterView::goHistoryView() {
    m_historyView = new HistoryView(this);
    pushWidgetToStackView(m_historyView);
}

void MasterView::goPreviousView() {
    const int count = ui->stackedWidget->count();
    if (count > 1) {
        QWidget* current = ui->stackedWidget->currentWidget();
        if (current == m_patientEditView) {
            IDatabase::getInstance().revertPatientEdit();
        }
        ui->stackedWidget->removeWidget(current);
        current->deleteLater();
        ui->stackedWidget->setCurrentIndex(ui->stackedWidget->count() - 1);
    }
    QWidget* active = ui->stackedWidget->currentWidget();
    if (active == m_patientView && m_patientView) {
        m_patientView->refreshView();
    }
    else if (active == m_departmentView && m_departmentView) {
        m_departmentView->refreshView();
    }
    else if (active == m_doctorView && m_doctorView) {
        m_doctorView->refreshView();
    }
    else if (active == m_historyView && m_historyView) {
        m_historyView->refreshView();
    }
    updateNavigationState();
}

void MasterView::onStackedWidgetCurrentChanged(int index) {
    Q_UNUSED(index);
    updateNavigationState();
}

void MasterView::pushWidgetToStackView(QWidget* widget) {
    ui->stackedWidget->addWidget(widget);
    ui->stackedWidget->setCurrentIndex(ui->stackedWidget->count() - 1);
    updateNavigationState();
}

void MasterView::updateNavigationState() {
    const int count = ui->stackedWidget->count();
    QWidget* current = ui->stackedWidget->currentWidget();
    const QString title = current ? current->windowTitle() : QStringLiteral("医院诊疗信息管理系统");
    ui->labelTitle->setText(title);
    if (m_navLabel) {
        m_navLabel->setText(QStringLiteral("当前位置：%1").arg(title));
    }

    const bool isLogin = (current == m_loginView);
    const bool canGoBack = (count > 1) && (current != m_welcomeView) && !isLogin;
    ui->btnBack->setEnabled(canGoBack);
    ui->btnLogout->setEnabled(!isLogin);
    if (m_actBack) {
        m_actBack->setEnabled(canGoBack);
    }
    if (m_actLogout) {
        m_actLogout->setEnabled(!isLogin);
    }
}

QString MasterView::revealSecret(const char* encoded) {
    QByteArray raw = QByteArray::fromBase64(encoded);
    const QByteArray key("qtsql");
    for (int i = 0; i < raw.size(); ++i) {
        raw[i] = static_cast<char>(raw.at(i) ^ key.at(i % key.size()));
    }
    return QString::fromUtf8(raw);
}
