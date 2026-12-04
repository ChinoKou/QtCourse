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

private:
    Ui::LoginView* ui;
};

#endif
