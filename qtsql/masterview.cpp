#include "masterview.h"

#include <QAction>
#include <QButtonGroup>
#include <QByteArray>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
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
    setWindowIcon(QIcon(QStringLiteral(":/icons/app_icon.svg")));
    initToolBar();
    initSideBar();

    m_dbStatusLabel = new QLabel(this);
    m_dbStatusLabel->setObjectName(QStringLiteral("labelDbStatus"));
    m_dbStatusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_dbStatusLabel->setMinimumWidth(120);
    statusBar()->addWidget(m_dbStatusLabel, 1);

    const QString devText = QString("%1  %2").arg(revealSecret("mO37l9nY"), revealSecret("Q0RBRVhAQEFIXEVEQQ=="));
    m_authorLabel = new QLabel(devText, this);
    m_authorLabel->setObjectName(QStringLiteral("labelAuthorStatus"));
    statusBar()->addPermanentWidget(m_authorLabel);

    connect(ui->stackedWidget, &QStackedWidget::currentChanged, this, &MasterView::onStackedWidgetCurrentChanged);
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &MasterView::applyColorScheme);

    applyColorScheme(QGuiApplication::styleHints()->colorScheme());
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
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    addToolBar(Qt::TopToolBarArea, m_toolBar);

    m_actBack = m_toolBar->addAction(QIcon(QStringLiteral(":/icons/back.svg")), QStringLiteral("返回"));
    m_actBack->setObjectName(QStringLiteral("actBack"));
    connect(m_actBack, &QAction::triggered, this, &MasterView::goPreviousView);

    m_navLabel = new QLabel(QStringLiteral("MediCore HIS  /  登录"), this);
    m_navLabel->setObjectName(QStringLiteral("labelToolBarNav"));
    m_toolBar->addWidget(m_navLabel);

    auto* spacer = new QWidget(this);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolBar->addWidget(spacer);

    m_dbPillLabel = new QLabel(QStringLiteral("SQLite 连接中"), this);
    m_dbPillLabel->setObjectName(QStringLiteral("labelDbPill"));
    m_toolBar->addWidget(m_dbPillLabel);

    m_userBadgeLabel = new QLabel(QStringLiteral("未登录"), this);
    m_userBadgeLabel->setObjectName(QStringLiteral("labelToolBarUser"));
    m_toolBar->addWidget(m_userBadgeLabel);

    m_actTheme = m_toolBar->addAction(QIcon(QStringLiteral(":/icons/theme.svg")), QStringLiteral("深色模式"));
    m_actTheme->setObjectName(QStringLiteral("actTheme"));
    m_actTheme->setCheckable(true);
    connect(m_actTheme, &QAction::toggled, this, &MasterView::onToggleDarkTheme);

    m_actLogout = m_toolBar->addAction(QIcon(QStringLiteral(":/icons/logout.svg")), QStringLiteral("注销"));
    m_actLogout->setObjectName(QStringLiteral("actLogout"));
    connect(m_actLogout, &QAction::triggered, this, &MasterView::goLoginView);
}

void MasterView::onToggleDarkTheme(bool dark) {
    applyColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
}

void MasterView::applyColorScheme(Qt::ColorScheme scheme) {
    const bool isDark = (scheme == Qt::ColorScheme::Dark);
    if (m_actTheme) {
        const QSignalBlocker blocker(m_actTheme);
        m_actTheme->setChecked(isDark);
        m_actTheme->setText(isDark ? QStringLiteral("浅色模式") : QStringLiteral("深色模式"));
    }
    const QString qssPath = isDark ? QStringLiteral(":/themes/medical-dark.qss") : QStringLiteral(":/themes/medical-light.qss");
    QFile file(qssPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(file.readAll()));
    }
}

void MasterView::initSideBar() {
    ui->labelBrandTitle->setText(QStringLiteral("MediCore HIS"));
    ui->labelBrandSub->setText(QStringLiteral("医院诊疗工作站"));
    ui->labelDevName->setText(QStringLiteral("%1 · %2").arg(revealSecret("mO37l9nY"), revealSecret("mcncldfHkcTUi9n/R5bj3A==")));
    ui->labelDevId->setText(revealSecret("Q0RBRVhAQEFIXEVEQQ=="));

    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);
    m_navGroup->addButton(ui->btnNavDashboard);
    m_navGroup->addButton(ui->btnNavPatient);
    m_navGroup->addButton(ui->btnNavDoctor);
    m_navGroup->addButton(ui->btnNavDepartment);
    m_navGroup->addButton(ui->btnNavHistory);

    connect(ui->btnNavDashboard, &QPushButton::clicked, this, [this]() {
        if (m_welcomeView) {
            switchModuleView(m_welcomeView);
            m_welcomeView->refreshDashboard();
        }
    });
    connect(ui->btnNavPatient, &QPushButton::clicked, this, &MasterView::goPatientView);
    connect(ui->btnNavDoctor, &QPushButton::clicked, this, &MasterView::goDoctorView);
    connect(ui->btnNavDepartment, &QPushButton::clicked, this, &MasterView::goDepartmentView);
    connect(ui->btnNavHistory, &QPushButton::clicked, this, &MasterView::goHistoryView);
}

void MasterView::initDatabaseConnection(const QString& dbPath) {
    QString errMsg;
    if (!IDatabase::getInstance().initDatabase(dbPath, &errMsg)) {
        m_dbStatusLabel->setText(QStringLiteral("数据库未连接：连接失败"));
        m_dbStatusLabel->setToolTip(errMsg);
        m_dbPillLabel->setText(QStringLiteral("数据库未连接"));
        m_dbPillLabel->setProperty("state", QStringLiteral("error"));
        style()->polish(m_dbPillLabel);
        QMessageBox::critical(this, QStringLiteral("数据库连接失败"), errMsg);
        return;
    }
    m_dbStatusLabel->setText(QStringLiteral("数据库已连接：%1").arg(IDatabase::getInstance().databasePath()));
    m_dbStatusLabel->setToolTip(IDatabase::getInstance().databasePath());
    m_dbPillLabel->setText(QStringLiteral("SQLite 已就绪"));
    m_dbPillLabel->setProperty("state", QStringLiteral("ok"));
    style()->polish(m_dbPillLabel);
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
    m_welcomeView->refreshDashboard();
    const QString fullName = IDatabase::getInstance().currentUserFullName();
    m_userBadgeLabel->setText(fullName.isEmpty() ? QStringLiteral("操作员：已登录") : QStringLiteral("操作员：%1").arg(fullName));
}

void MasterView::switchModuleView(QWidget* targetView) {
    while (ui->stackedWidget->count() > 2) {
        QWidget* top = ui->stackedWidget->widget(ui->stackedWidget->count() - 1);
        if (top == m_patientEditView) {
            IDatabase::getInstance().revertPatientEdit();
            m_patientEditView = nullptr;
        }
        if (top == m_patientView) {
            m_patientView = nullptr;
        }
        else if (top == m_doctorView) {
            m_doctorView = nullptr;
        }
        else if (top == m_departmentView) {
            m_departmentView = nullptr;
        }
        else if (top == m_historyView) {
            m_historyView = nullptr;
        }
        ui->stackedWidget->removeWidget(top);
        top->deleteLater();
    }
    if (targetView && targetView != m_welcomeView) {
        pushWidgetToStackView(targetView);
    }
    else {
        ui->stackedWidget->setCurrentWidget(m_welcomeView);
        updateNavigationState();
    }
}

void MasterView::goPatientView() {
    if (ui->stackedWidget->currentWidget() == m_patientView && m_patientView) {
        m_patientView->refreshView();
        return;
    }
    m_patientView = new PatientView(this);
    connect(m_patientView, &PatientView::goPatientEditView, this, &MasterView::goPatientEditView);
    switchModuleView(m_patientView);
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
    if (ui->stackedWidget->currentWidget() == m_departmentView && m_departmentView) {
        m_departmentView->refreshView();
        return;
    }
    m_departmentView = new DepartmentView(this);
    switchModuleView(m_departmentView);
}

void MasterView::goDoctorView() {
    if (ui->stackedWidget->currentWidget() == m_doctorView && m_doctorView) {
        m_doctorView->refreshView();
        return;
    }
    m_doctorView = new DoctorView(this);
    switchModuleView(m_doctorView);
}

void MasterView::goHistoryView() {
    if (ui->stackedWidget->currentWidget() == m_historyView && m_historyView) {
        m_historyView->refreshView();
        return;
    }
    m_historyView = new HistoryView(this);
    switchModuleView(m_historyView);
}

void MasterView::goPreviousView() {
    const int count = ui->stackedWidget->count();
    if (count > 1) {
        QWidget* current = ui->stackedWidget->currentWidget();
        if (current == m_patientEditView) {
            IDatabase::getInstance().revertPatientEdit();
            m_patientEditView = nullptr;
        }
        else if (current == m_patientView) {
            m_patientView = nullptr;
        }
        else if (current == m_doctorView) {
            m_doctorView = nullptr;
        }
        else if (current == m_departmentView) {
            m_departmentView = nullptr;
        }
        else if (current == m_historyView) {
            m_historyView = nullptr;
        }
        ui->stackedWidget->removeWidget(current);
        current->deleteLater();
        ui->stackedWidget->setCurrentIndex(ui->stackedWidget->count() - 1);
    }
    QWidget* active = ui->stackedWidget->currentWidget();
    if (active == m_welcomeView && m_welcomeView) {
        m_welcomeView->refreshDashboard();
    }
    else if (active == m_patientView && m_patientView) {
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

    const bool isLogin = (current == m_loginView);
    ui->sidebarFrame->setVisible(!isLogin);
    if (m_toolBar) {
        m_toolBar->setVisible(!isLogin);
    }

    if (m_navLabel) {
        m_navLabel->setText(QStringLiteral("工作台  /  %1").arg(title));
    }

    const bool canGoBack = (count > 1) && (current != m_welcomeView) && !isLogin;
    if (m_actBack) {
        m_actBack->setEnabled(canGoBack);
    }
    if (m_actLogout) {
        m_actLogout->setEnabled(!isLogin);
    }

    if (current == m_welcomeView) {
        ui->btnNavDashboard->setChecked(true);
    }
    else if (current == m_patientView || current == m_patientEditView) {
        ui->btnNavPatient->setChecked(true);
    }
    else if (current == m_doctorView) {
        ui->btnNavDoctor->setChecked(true);
    }
    else if (current == m_departmentView) {
        ui->btnNavDepartment->setChecked(true);
    }
    else if (current == m_historyView) {
        ui->btnNavHistory->setChecked(true);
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
