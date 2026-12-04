#ifndef DOCTORVIEW_H
#define DOCTORVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class DoctorView;
}
QT_END_NAMESPACE

class DoctorView : public QWidget {
    Q_OBJECT

public:
    explicit DoctorView(QWidget* parent = nullptr);
    ~DoctorView() override;

    void refreshView();

private slots:
    void onSearchClicked();
    void onResetClicked();
    void onAddClicked();
    void onDeleteClicked();
    void onEditClicked();
    void updateActionStates();

private:
    bool promptDoctorForm(const QString& title, QString* employeeNo, QString* name, QString* departmentId);

    Ui::DoctorView* ui;
};

#endif
