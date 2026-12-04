#include "patienteditview.h"

#include <QPushButton>

#include "ui_patienteditview.h"

PatientEditView::PatientEditView(QWidget* parent) : QWidget(parent), ui(new Ui::PatientEditView) {
    ui->setupUi(this);
    connect(ui->btnSave, &QPushButton::clicked, this, &PatientEditView::goPreviousView);
    connect(ui->btnCancel, &QPushButton::clicked, this, &PatientEditView::goPreviousView);
}

PatientEditView::~PatientEditView() {
    delete ui;
}
