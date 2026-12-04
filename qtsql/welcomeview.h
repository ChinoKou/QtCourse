#ifndef WELCOMEVIEW_H
#define WELCOMEVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class WelcomeView;
}
QT_END_NAMESPACE

class WelcomeView : public QWidget {
    Q_OBJECT

public:
    explicit WelcomeView(QWidget* parent = nullptr);
    ~WelcomeView() override;

    void refreshDashboard();

signals:
    void goDepartmentView();
    void goDoctorView();
    void goPatientView();
    void goHistoryView();

private:
    Ui::WelcomeView* ui;
};

#endif
