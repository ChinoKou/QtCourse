#include "welcomeview.h"

#include <QDate>
#include <QListWidget>
#include <QPushButton>
#include <QSqlQuery>

#include "idatabase.h"
#include "ui_welcomeview.h"

WelcomeView::WelcomeView(QWidget* parent) : QWidget(parent), ui(new Ui::WelcomeView) {
    ui->setupUi(this);
    connect(ui->btnDepartment, &QPushButton::clicked, this, &WelcomeView::goDepartmentView);
    connect(ui->btnDoctor, &QPushButton::clicked, this, &WelcomeView::goDoctorView);
    connect(ui->btnPatient, &QPushButton::clicked, this, &WelcomeView::goPatientView);
    connect(ui->btnHistory, &QPushButton::clicked, this, &WelcomeView::goHistoryView);
    refreshDashboard();
}

WelcomeView::~WelcomeView() {
    delete ui;
}

void WelcomeView::refreshDashboard() {
    IDatabase& db = IDatabase::getInstance();
    const QString userName = db.currentUserFullName().isEmpty() ? QStringLiteral("操作员") : db.currentUserFullName();
    ui->labelGreeting->setText(QStringLiteral("欢迎回来，%1").arg(userName));
    ui->labelDateBadge->setText(QDate::currentDate().toString(QStringLiteral("yyyy 年 MM 月 dd 日")));

    ui->labelPatientCount->setText(QString::number(db.countTableRows(QStringLiteral("Patient"))));
    ui->labelDoctorCount->setText(QString::number(db.countTableRows(QStringLiteral("Doctor"))));
    ui->labelDeptCount->setText(QString::number(db.countTableRows(QStringLiteral("Department"))));
    ui->labelHistoryCount->setText(QString::number(db.countTableRows(QStringLiteral("History"))));

    ui->listRecentHistory->clear();
    if (db.isConnected()) {
        QSqlQuery query(db.database());
        if (query.exec(QStringLiteral("SELECT COALESCE(u.FULLNAME, '系统'), h.EVENT, h.TIMESTAMP "
                                      "FROM History h LEFT JOIN User u ON h.USER_ID = u.ID "
                                      "ORDER BY h.TIMESTAMP DESC LIMIT 5;"))) {
            while (query.next()) {
                const QString line = QStringLiteral("[%1]  %2  ·  %3")
                                         .arg(query.value(2).toString(), query.value(0).toString(), query.value(1).toString());
                ui->listRecentHistory->addItem(line);
            }
        }
    }
    if (ui->listRecentHistory->count() == 0) {
        ui->listRecentHistory->addItem(QStringLiteral("暂无操作记录"));
    }
}
