#include "doctorview.h"

#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlRecord>
#include <QSqlRelationalDelegate>
#include <QSqlRelationalTableModel>
#include <QTableView>
#include <QVBoxLayout>

#include "idatabase.h"
#include "ui_doctorview.h"

DoctorView::DoctorView(QWidget* parent) : QWidget(parent), ui(new Ui::DoctorView) {
    ui->setupUi(this);

    IDatabase& db = IDatabase::getInstance();
    QSqlRelationalTableModel* model = db.doctorTabModel();
    QItemSelectionModel* selection = db.doctorSelection();
    if (model && selection) {
        ui->tableView->setModel(model);
        ui->tableView->setSelectionModel(selection);
        ui->tableView->setFocusPolicy(Qt::NoFocus);
        ui->tableView->setItemDelegate(new QSqlRelationalDelegate(ui->tableView));
        ui->tableView->setAlternatingRowColors(true);
        ui->tableView->verticalHeader()->setVisible(false);
        ui->tableView->verticalHeader()->setDefaultSectionSize(38);
        ui->tableView->setColumnHidden(model->fieldIndex(QStringLiteral("ID")), true);
        ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        ui->tableView->horizontalHeader()->setStretchLastSection(true);

        connect(selection, &QItemSelectionModel::currentRowChanged, this, &DoctorView::updateActionStates);
        connect(selection, &QItemSelectionModel::selectionChanged, this, &DoctorView::updateActionStates);
    }

    connect(ui->btnSearch, &QPushButton::clicked, this, &DoctorView::onSearchClicked);
    connect(ui->editSearch, &QLineEdit::returnPressed, this, &DoctorView::onSearchClicked);
    connect(ui->btnReset, &QPushButton::clicked, this, &DoctorView::onResetClicked);
    connect(ui->btnAdd, &QPushButton::clicked, this, &DoctorView::onAddClicked);
    connect(ui->btnDelete, &QPushButton::clicked, this, &DoctorView::onDeleteClicked);
    connect(ui->btnEdit, &QPushButton::clicked, this, &DoctorView::onEditClicked);
    connect(ui->tableView, &QTableView::doubleClicked, this, &DoctorView::onEditClicked);

    refreshView();
}

DoctorView::~DoctorView() {
    delete ui;
}

void DoctorView::refreshView() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.isConnected() || !db.doctorTabModel()) {
        ui->labelResultInfo->setText(QStringLiteral("数据库未连接，无法显示医生列表。"));
        ui->btnAdd->setEnabled(false);
        ui->btnSearch->setEnabled(false);
        ui->btnReset->setEnabled(false);
        updateActionStates();
        return;
    }

    db.doctorTabModel()->select();
    ui->btnAdd->setEnabled(true);
    ui->btnSearch->setEnabled(true);
    ui->btnReset->setEnabled(true);

    const int count = db.doctorTabModel()->rowCount();
    if (count == 0) {
        ui->labelResultInfo->setText(QStringLiteral("未找到符合条件的医生记录（0 条）。"));
    }
    else {
        ui->labelResultInfo->setText(QStringLiteral("共显示 %1 位医生").arg(count));
    }
    updateActionStates();
}

void DoctorView::updateActionStates() {
    IDatabase& db = IDatabase::getInstance();
    const bool hasRow = db.isConnected() && db.doctorSelection() && db.doctorSelection()->currentIndex().isValid() && db.doctorTabModel() && db.doctorTabModel()->rowCount() > 0;
    ui->btnDelete->setEnabled(hasRow);
    ui->btnEdit->setEnabled(hasRow);
}

bool DoctorView::promptDoctorForm(const QString& title, QString* employeeNo, QString* name, QString* departmentId) {
    const auto depts = IDatabase::getInstance().listDepartments();
    if (depts.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("当前没有可选科室，请先添加科室信息。"));
        return false;
    }

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("dialogDoctorEdit"));
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(360);

    auto* rootLayout = new QVBoxLayout(&dlg);
    auto* formLayout = new QFormLayout();
    auto* editEmpNo = new QLineEdit(employeeNo ? *employeeNo : QString(), &dlg);
    editEmpNo->setObjectName(QStringLiteral("editDocEmpNo"));
    editEmpNo->setPlaceholderText(QStringLiteral("例如 D202407"));
    auto* editName = new QLineEdit(name ? *name : QString(), &dlg);
    editName->setObjectName(QStringLiteral("editDocName"));
    editName->setPlaceholderText(QStringLiteral("请输入医生姓名"));
    auto* comboDept = new QComboBox(&dlg);
    comboDept->setObjectName(QStringLiteral("comboDocDept"));
    for (const auto& pair : depts) {
        comboDept->addItem(pair.second, pair.first);
    }
    if (departmentId && !departmentId->isEmpty()) {
        int idx = comboDept->findData(*departmentId);
        if (idx < 0) {
            idx = comboDept->findText(*departmentId);
        }
        if (idx >= 0) {
            comboDept->setCurrentIndex(idx);
        }
    }

    formLayout->addRow(QStringLiteral("医生工号："), editEmpNo);
    formLayout->addRow(QStringLiteral("医生姓名："), editName);
    formLayout->addRow(QStringLiteral("所属科室："), comboDept);
    rootLayout->addLayout(formLayout);

    auto* btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    auto* btnCancel = new QPushButton(QStringLiteral("取消"), &dlg);
    btnCancel->setObjectName(QStringLiteral("btnDialogCancel"));
    auto* btnSave = new QPushButton(QStringLiteral("保存"), &dlg);
    btnSave->setObjectName(QStringLiteral("btnDialogSave"));
    btnSave->setDefault(true);
    btnLayout->addWidget(btnCancel);
    btnLayout->addWidget(btnSave);
    rootLayout->addLayout(btnLayout);

    connect(btnCancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnSave, &QPushButton::clicked, &dlg, &QDialog::accept);

    if (dlg.exec() != QDialog::Accepted) {
        return false;
    }
    if (employeeNo) {
        *employeeNo = editEmpNo->text().trimmed();
    }
    if (name) {
        *name = editName->text().trimmed();
    }
    if (departmentId) {
        *departmentId = comboDept->currentData().toString();
    }
    return true;
}

void DoctorView::onSearchClicked() {
    if (!IDatabase::getInstance().searchDoctor(ui->editSearch->text())) {
        QMessageBox::warning(this, QStringLiteral("查询失败"), IDatabase::getInstance().lastError());
    }
    refreshView();
}

void DoctorView::onResetClicked() {
    ui->editSearch->clear();
    IDatabase::getInstance().searchDoctor(QString());
    refreshView();
}

void DoctorView::onAddClicked() {
    QString empNo;
    QString name;
    QString deptId;
    if (!promptDoctorForm(QStringLiteral("新增医生"), &empNo, &name, &deptId)) {
        return;
    }
    QString errMsg;
    if (!IDatabase::getInstance().addDoctor(empNo, name, deptId, &errMsg)) {
        QMessageBox::warning(this, QStringLiteral("新增医生失败"), errMsg);
        return;
    }
    refreshView();
}

void DoctorView::onEditClicked() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.doctorSelection() || !db.doctorSelection()->currentIndex().isValid()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要修改的医生。"));
        return;
    }
    const QSqlRecord rec = db.doctorTabModel()->record(db.doctorSelection()->currentIndex().row());
    QString empNo = rec.value(QStringLiteral("EMPLOYEENO")).toString();
    QString name = rec.value(QStringLiteral("NAME")).toString();
    QString deptVal = rec.value(db.doctorTabModel()->fieldIndex(QStringLiteral("DEPARTMENT_ID"))).toString();

    if (!promptDoctorForm(QStringLiteral("修改医生信息"), &empNo, &name, &deptVal)) {
        return;
    }
    QString errMsg;
    if (!db.updateCurrentDoctor(empNo, name, deptVal, &errMsg)) {
        QMessageBox::warning(this, QStringLiteral("修改医生失败"), errMsg);
        return;
    }
    refreshView();
}

void DoctorView::onDeleteClicked() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.doctorSelection() || !db.doctorSelection()->currentIndex().isValid()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要删除的医生。"));
        return;
    }
    const QSqlRecord rec = db.doctorTabModel()->record(db.doctorSelection()->currentIndex().row());
    const QString docName = rec.value(QStringLiteral("NAME")).toString();
    const auto reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除医生 \"%1\" 的记录吗？").arg(docName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }
    QString errMsg;
    if (!db.deleteCurrentDoctor(&errMsg)) {
        QMessageBox::warning(this, QStringLiteral("删除医生失败"), errMsg);
        return;
    }
    refreshView();
}
