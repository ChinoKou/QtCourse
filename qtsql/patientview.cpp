#include "patientview.h"

#include <QPushButton>

#include "ui_patientview.h"

PatientView::PatientView(QWidget* parent) : QWidget(parent), ui(new Ui::PatientView) {
    ui->setupUi(this);
    connect(ui->btnAdd, &QPushButton::clicked, this, [this]() { emit goPatientEditView(-1); });
    connect(ui->btnEdit, &QPushButton::clicked, this, [this]() { emit goPatientEditView(0); });
}

PatientView::~PatientView() {
    delete ui;
}
