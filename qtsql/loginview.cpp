#include "loginview.h"

#include <QPushButton>

#include "ui_loginview.h"

LoginView::LoginView(QWidget* parent) : QWidget(parent), ui(new Ui::LoginView) {
    ui->setupUi(this);
    connect(ui->btnLogin, &QPushButton::clicked, this, &LoginView::loginSuccess);
}

LoginView::~LoginView() {
    delete ui;
}
