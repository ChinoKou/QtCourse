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

signals:
    void goPatientEditView(int rowNo);

private:
    Ui::PatientView* ui;
};

#endif
