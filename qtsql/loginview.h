#ifndef LOGINVIEW_H
#define LOGINVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class LoginView;
}
QT_END_NAMESPACE

class LoginView : public QWidget {
    Q_OBJECT

public:
    explicit LoginView(QWidget* parent = nullptr);
    ~LoginView() override;

signals:
    void loginSuccess();

private slots:
    void onLoginClicked();
    void onRegisterClicked();
    void onSubmitRegisterClicked();
    void onCancelRegisterClicked();

private:
    void setRegisterMode(bool enabled);
    void setHintMessage(const QString& text, bool isError);

    Ui::LoginView* ui;
};

#endif
