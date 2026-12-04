#include "loginview.h"

#include <QAction>
#include <QIcon>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>

#include "idatabase.h"
#include "ui_loginview.h"

LoginView::LoginView(QWidget* parent) : QWidget(parent), ui(new Ui::LoginView) {
    ui->setupUi(this);
    setRegisterMode(false);
    attachPasswordToggle(ui->editPassword);
    attachPasswordToggle(ui->editConfirmPassword);

    connect(ui->btnLogin, &QPushButton::clicked, this, &LoginView::onLoginClicked);
    connect(ui->btnRegister, &QPushButton::clicked, this, &LoginView::onRegisterClicked);
    connect(ui->btnSubmitRegister, &QPushButton::clicked, this, &LoginView::onSubmitRegisterClicked);
    connect(ui->btnCancelRegister, &QPushButton::clicked, this, &LoginView::onCancelRegisterClicked);
    connect(ui->editPassword, &QLineEdit::returnPressed, this, &LoginView::onLoginClicked);
}

LoginView::~LoginView() {
    delete ui;
}

void LoginView::attachPasswordToggle(QLineEdit* edit) {
    auto* toggleAct = edit->addAction(QIcon(QStringLiteral(":/icons/eye.svg")), QLineEdit::TrailingPosition);
    toggleAct->setCheckable(true);
    connect(toggleAct, &QAction::toggled, edit, [edit](bool visible) {
        edit->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);
    });
}

void LoginView::setRegisterMode(bool enabled) {
    ui->labelFullName->setVisible(enabled);
    ui->editFullName->setVisible(enabled);
    ui->labelConfirmPassword->setVisible(enabled);
    ui->editConfirmPassword->setVisible(enabled);
    ui->btnSubmitRegister->setVisible(enabled);
    ui->btnCancelRegister->setVisible(enabled);
    ui->btnLogin->setVisible(!enabled);
    ui->btnRegister->setVisible(!enabled);
    ui->labelWelcome->setText(enabled ? QStringLiteral("注册操作员账号") : QStringLiteral("操作员安全登录"));
    ui->labelFormSub->setText(enabled ? QStringLiteral("填写以下信息创建新的工作站登录凭据") : QStringLiteral("请使用医院工作站授权账号登录系统"));
}

void LoginView::setHintMessage(const QString& text, bool isError) {
    ui->labelHint->setText(text);
    ui->labelHint->setProperty("state", isError ? QStringLiteral("error") : QStringLiteral("ok"));
    ui->labelHint->setVisible(!text.isEmpty());
    style()->polish(ui->labelHint);
}

void LoginView::onLoginClicked() {
    const QString userName = ui->editUsername->text().trimmed();
    const QString password = ui->editPassword->text();
    if (userName.isEmpty()) {
        setHintMessage(QStringLiteral("请输入用户名。"), true);
        ui->editUsername->setFocus();
        return;
    }
    if (password.isEmpty()) {
        setHintMessage(QStringLiteral("请输入密码。"), true);
        ui->editPassword->setFocus();
        return;
    }

    const QString status = IDatabase::getInstance().userLogin(userName, password);
    if (status == QStringLiteral("loginOK")) {
        setHintMessage(QStringLiteral("验证通过，正在进入工作台..."), false);
        emit loginSuccess();
    }
    else if (status == QStringLiteral("wrongUsername")) {
        setHintMessage(QStringLiteral("用户名不存在，请检查输入或先注册账号。"), true);
        ui->editUsername->setFocus();
    }
    else if (status == QStringLiteral("wrongPassword")) {
        setHintMessage(QStringLiteral("密码错误，请重新输入。"), true);
        ui->editPassword->clear();
        ui->editPassword->setFocus();
    }
    else if (status == QStringLiteral("databaseNotConnected")) {
        setHintMessage(QStringLiteral("数据库未连接，无法执行登录验证。"), true);
    }
    else {
        setHintMessage(QStringLiteral("登录查询异常：%1").arg(IDatabase::getInstance().lastError()), true);
    }
}

void LoginView::onRegisterClicked() {
    ui->editFullName->clear();
    ui->editConfirmPassword->clear();
    ui->editPassword->clear();
    setRegisterMode(true);
    setHintMessage(QStringLiteral("请填写完整信息并提交注册。"), false);
}

void LoginView::onSubmitRegisterClicked() {
    const QString fullName = ui->editFullName->text().trimmed();
    const QString userName = ui->editUsername->text().trimmed();
    const QString password = ui->editPassword->text();
    const QString confirmPassword = ui->editConfirmPassword->text();

    if (fullName.isEmpty() || userName.isEmpty() || password.isEmpty()) {
        setHintMessage(QStringLiteral("姓名、用户名和密码均为必填项。"), true);
        return;
    }
    if (password != confirmPassword) {
        setHintMessage(QStringLiteral("两次输入的密码不一致。"), true);
        ui->editConfirmPassword->clear();
        ui->editConfirmPassword->setFocus();
        return;
    }

    QString errMsg;
    if (!IDatabase::getInstance().registerUser(fullName, userName, password, &errMsg)) {
        setHintMessage(errMsg, true);
        return;
    }

    setRegisterMode(false);
    ui->editPassword->clear();
    setHintMessage(QStringLiteral("账号 \"%1\" 注册成功，请登录。").arg(userName), false);
}

void LoginView::onCancelRegisterClicked() {
    setRegisterMode(false);
    setHintMessage(QString(), false);
}
