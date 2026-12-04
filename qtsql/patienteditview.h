#ifndef PATIENTEDITVIEW_H
#define PATIENTEDITVIEW_H

#include <QWidget>

class QDataWidgetMapper;

QT_BEGIN_NAMESPACE
namespace Ui {
class PatientEditView;
}
QT_END_NAMESPACE

class PatientEditView : public QWidget {
    Q_OBJECT

public:
    explicit PatientEditView(int rowNo, bool isNewRecord, QWidget* parent = nullptr);
    ~PatientEditView() override;

signals:
    void goPreviousView();

private slots:
    void onSaveClicked();
    void onCancelClicked();
    void updateCalculatedMetrics();

private:
    int calculateAge(const QDate& dob) const;
    void setValidationMessage(const QString& text);

    Ui::PatientEditView* ui;
    QDataWidgetMapper* m_dataMapper = nullptr;
    int m_rowNo = -1;
    bool m_isNewRecord = false;
};

#endif
