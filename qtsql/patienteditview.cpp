#include "patienteditview.h"

#include <QComboBox>
#include <QDataWidgetMapper>
#include <QDate>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSqlRecord>
#include <QSqlTableModel>

#include "idatabase.h"
#include "ui_patienteditview.h"

PatientEditView::PatientEditView(int rowNo, bool isNewRecord, QWidget* parent) : QWidget(parent), ui(new Ui::PatientEditView), m_rowNo(rowNo), m_isNewRecord(isNewRecord) {
    ui->setupUi(this);

    m_dataMapper = new QDataWidgetMapper(this);
    QSqlTableModel* tabModel = IDatabase::getInstance().patientTabModel();
    if (tabModel) {
        m_dataMapper->setModel(tabModel);
        m_dataMapper->setSubmitPolicy(QDataWidgetMapper::ManualSubmit);

        m_dataMapper->addMapping(ui->editId, tabModel->fieldIndex(QStringLiteral("ID")));
        m_dataMapper->addMapping(ui->editName, tabModel->fieldIndex(QStringLiteral("NAME")));
        m_dataMapper->addMapping(ui->editIdCard, tabModel->fieldIndex(QStringLiteral("ID_CARD")));
        m_dataMapper->addMapping(ui->comboSex, tabModel->fieldIndex(QStringLiteral("SEX")), "currentIndex");
        m_dataMapper->addMapping(ui->dateDob, tabModel->fieldIndex(QStringLiteral("DOB")));
        m_dataMapper->addMapping(ui->spinHeight, tabModel->fieldIndex(QStringLiteral("HEIGHT")));
        m_dataMapper->addMapping(ui->spinWeight, tabModel->fieldIndex(QStringLiteral("WEIGHT")));
        m_dataMapper->addMapping(ui->editPhone, tabModel->fieldIndex(QStringLiteral("MOBILEPHONE")));

        if (m_rowNo >= 0 && m_rowNo < tabModel->rowCount()) {
            m_dataMapper->setCurrentIndex(m_rowNo);
        }
    }

    updateCalculatedAge();
    connect(ui->dateDob, &QDateEdit::dateChanged, this, &PatientEditView::updateCalculatedAge);
    connect(ui->btnSave, &QPushButton::clicked, this, &PatientEditView::onSaveClicked);
    connect(ui->btnCancel, &QPushButton::clicked, this, &PatientEditView::onCancelClicked);
}

PatientEditView::~PatientEditView() {
    delete ui;
}

int PatientEditView::calculateAge(const QDate& dob) const {
    if (!dob.isValid()) {
        return 0;
    }
    const QDate today = QDate::currentDate();
    int age = today.year() - dob.year();
    if (today.month() < dob.month() || (today.month() == dob.month() && today.day() < dob.day())) {
        --age;
    }
    return qMax(0, age);
}

void PatientEditView::updateCalculatedAge() {
    ui->labelAgeValue->setText(QStringLiteral("%1 岁").arg(calculateAge(ui->dateDob->date())));
}

void PatientEditView::setValidationMessage(const QString& text) {
    ui->labelValidation->setText(text);
    ui->labelValidation->setStyleSheet(QStringLiteral("color: #DC2626;"));
}

void PatientEditView::onSaveClicked() {
    const QString name = ui->editName->text().trimmed();
    const QString idCard = ui->editIdCard->text().trimmed().toUpper();
    const QString phone = ui->editPhone->text().trimmed();

    ui->editName->setText(name);
    ui->editIdCard->setText(idCard);
    ui->editPhone->setText(phone);

    if (name.isEmpty()) {
        setValidationMessage(QStringLiteral("患者姓名不能为空。"));
        ui->editName->setFocus();
        return;
    }

    static const QRegularExpression idCardRe(QStringLiteral("^\\d{17}[\\dX]$"));
    if (!idCardRe.match(idCard).hasMatch()) {
        setValidationMessage(QStringLiteral("请输入合法的 18 位身份证号。"));
        ui->editIdCard->setFocus();
        return;
    }

    if (IDatabase::getInstance().isIdCardDuplicate(idCard, ui->editId->text())) {
        setValidationMessage(QStringLiteral("该身份证号已存在于患者档案中，请核对后重试。"));
        ui->editIdCard->setFocus();
        return;
    }

    if (ui->spinHeight->value() <= 0.0 || ui->spinWeight->value() <= 0.0) {
        setValidationMessage(QStringLiteral("身高和体重必须大于 0。"));
        return;
    }

    static const QRegularExpression phoneRe(QStringLiteral("^1[3-9]\\d{9}$"));
    if (!phoneRe.match(phone).hasMatch()) {
        setValidationMessage(QStringLiteral("请输入合法的 11 位手机号码。"));
        ui->editPhone->setFocus();
        return;
    }

    if (!m_dataMapper || !m_dataMapper->submit()) {
        setValidationMessage(QStringLiteral("表单数据映射提交失败。"));
        return;
    }

    QSqlTableModel* tabModel = IDatabase::getInstance().patientTabModel();
    if (tabModel && m_rowNo >= 0 && m_rowNo < tabModel->rowCount()) {
        const auto updateField = [&](const QString& fieldName, const QVariant& value) {
            const int col = tabModel->fieldIndex(fieldName);
            if (col >= 0) {
                tabModel->setData(tabModel->index(m_rowNo, col), value);
            }
        };
        updateField(QStringLiteral("DOB"), ui->dateDob->date().toString(QStringLiteral("yyyy-MM-dd")));
        updateField(QStringLiteral("SEX"), ui->comboSex->currentIndex());
        updateField(QStringLiteral("AGE"), calculateAge(ui->dateDob->date()));
    }

    QString errMsg;
    if (!IDatabase::getInstance().submitPatientEdit(&errMsg)) {
        setValidationMessage(errMsg);
        QMessageBox::critical(this, QStringLiteral("保存失败"), errMsg);
        return;
    }

    IDatabase::getInstance().recordHistory(
        QStringLiteral("%1患者档案：%2（身份证：%3）").arg(m_isNewRecord ? QStringLiteral("新增") : QStringLiteral("修改"), name, idCard));
    emit goPreviousView();
}

void PatientEditView::onCancelClicked() {
    IDatabase::getInstance().revertPatientEdit();
    emit goPreviousView();
}
