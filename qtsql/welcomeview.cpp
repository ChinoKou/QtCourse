#include "welcomeview.h"

#include <QPushButton>

#include "ui_welcomeview.h"

WelcomeView::WelcomeView(QWidget* parent) : QWidget(parent), ui(new Ui::WelcomeView) {
    ui->setupUi(this);
    connect(ui->btnDepartment, &QPushButton::clicked, this, &WelcomeView::goDepartmentView);
    connect(ui->btnDoctor, &QPushButton::clicked, this, &WelcomeView::goDoctorView);
    connect(ui->btnPatient, &QPushButton::clicked, this, &WelcomeView::goPatientView);
    connect(ui->btnHistory, &QPushButton::clicked, this, &WelcomeView::goHistoryView);
}

WelcomeView::~WelcomeView() {
    delete ui;
}
