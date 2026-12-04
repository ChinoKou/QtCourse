#ifndef DEPARTMENTVIEW_H
#define DEPARTMENTVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class DepartmentView;
}
QT_END_NAMESPACE

class DepartmentView : public QWidget {
    Q_OBJECT

public:
    explicit DepartmentView(QWidget* parent = nullptr);
    ~DepartmentView() override;

    void refreshView();

private slots:
    void onSearchClicked();
    void onResetClicked();
    void onAddClicked();
    void onDeleteClicked();
    void onEditClicked();
    void updateActionStates();

private:
    bool promptDepartmentName(const QString& title, const QString& initialName, QString* outName);

    Ui::DepartmentView* ui;
};

#endif
