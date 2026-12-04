#ifndef PATIENTEDITVIEW_H
#define PATIENTEDITVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class PatientEditView;
}
QT_END_NAMESPACE

class PatientEditView : public QWidget {
    Q_OBJECT

public:
    explicit PatientEditView(QWidget* parent = nullptr);
    ~PatientEditView() override;

signals:
    void goPreviousView();

private:
    Ui::PatientEditView* ui;
};

#endif
