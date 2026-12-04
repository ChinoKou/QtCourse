#ifndef PATIENTVIEW_H
#define PATIENTVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class PatientView;
}
QT_END_NAMESPACE

class PatientView : public QWidget {
    Q_OBJECT

public:
    explicit PatientView(QWidget* parent = nullptr);
    ~PatientView() override;

    void refreshView();

signals:
    void goPatientEditView(int rowNo);

private slots:
    void onSearchClicked();
    void onResetClicked();
    void onAddClicked();
    void onDeleteClicked();
    void onEditClicked();
    void updateActionStates();

private:
    Ui::PatientView* ui;
};

#endif
