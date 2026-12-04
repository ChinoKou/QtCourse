#include "departmentview.h"

#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QTableView>
#include <QVBoxLayout>

#include "idatabase.h"
#include "ui_departmentview.h"

DepartmentView::DepartmentView(QWidget* parent) : QWidget(parent), ui(new Ui::DepartmentView) {
    ui->setupUi(this);

    IDatabase& db = IDatabase::getInstance();
    QSqlTableModel* model = db.departmentTabModel();
    QItemSelectionModel* selection = db.departmentSelection();
    if (model && selection) {
        ui->tableView->setModel(model);
        ui->tableView->setSelectionModel(selection);
        ui->tableView->setFocusPolicy(Qt::NoFocus);
        ui->tableView->setAlternatingRowColors(true);
        ui->tableView->verticalHeader()->setVisible(false);
        ui->tableView->verticalHeader()->setDefaultSectionSize(38);
        ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        ui->tableView->horizontalHeader()->setStretchLastSection(true);

        connect(selection, &QItemSelectionModel::currentRowChanged, this, &DepartmentView::updateActionStates);
        connect(selection, &QItemSelectionModel::selectionChanged, this, &DepartmentView::updateActionStates);
    }

    connect(ui->btnSearch, &QPushButton::clicked, this, &DepartmentView::onSearchClicked);
    connect(ui->editSearch, &QLineEdit::returnPressed, this, &DepartmentView::onSearchClicked);
    connect(ui->btnReset, &QPushButton::clicked, this, &DepartmentView::onResetClicked);
    connect(ui->btnAdd, &QPushButton::clicked, this, &DepartmentView::onAddClicked);
    connect(ui->btnDelete, &QPushButton::clicked, this, &DepartmentView::onDeleteClicked);
    connect(ui->btnEdit, &QPushButton::clicked, this, &DepartmentView::onEditClicked);
    connect(ui->tableView, &QTableView::doubleClicked, this, &DepartmentView::onEditClicked);

    refreshView();
}

DepartmentView::~DepartmentView() {
    delete ui;
}

void DepartmentView::refreshView() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.isConnected() || !db.departmentTabModel()) {
        ui->labelResultInfo->setText(QStringLiteral("数据库未连接，无法显示科室列表。"));
        ui->btnAdd->setEnabled(false);
        ui->btnSearch->setEnabled(false);
        ui->btnReset->setEnabled(false);
        updateActionStates();
        return;
    }

    ui->btnAdd->setEnabled(true);
    ui->btnSearch->setEnabled(true);
    ui->btnReset->setEnabled(true);

    const int count = db.departmentTabModel()->rowCount();
    if (count == 0) {
        ui->labelResultInfo->setText(QStringLiteral("未找到符合条件的科室记录（0 条）。"));
    }
    else {
        ui->labelResultInfo->setText(QStringLiteral("共显示 %1 个科室").arg(count));
    }
    updateActionStates();
}

void DepartmentView::updateActionStates() {
    IDatabase& db = IDatabase::getInstance();
    const bool hasRow = db.isConnected() && db.departmentSelection() && db.departmentSelection()->currentIndex().isValid() && db.departmentTabModel() && db.departmentTabModel()->rowCount() > 0;
    ui->btnDelete->setEnabled(hasRow);
    ui->btnEdit->setEnabled(hasRow);
}

bool DepartmentView::promptDepartmentName(const QString& title, const QString& initialName, QString* outName) {
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("dialogDepartmentEdit"));
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(340);

    auto* rootLayout = new QVBoxLayout(&dlg);
    auto* formLayout = new QFormLayout();
    auto* editName = new QLineEdit(initialName, &dlg);
    editName->setObjectName(QStringLiteral("editDeptName"));
    editName->setPlaceholderText(QStringLiteral("请输入科室名称"));
    formLayout->addRow(QStringLiteral("科室名称："), editName);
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
    if (outName) {
        *outName = editName->text().trimmed();
    }
    return true;
}

void DepartmentView::onSearchClicked() {
    if (!IDatabase::getInstance().searchDepartment(ui->editSearch->text())) {
        QMessageBox::warning(this, QStringLiteral("查询失败"), IDatabase::getInstance().lastError());
    }
    refreshView();
}

void DepartmentView::onResetClicked() {
    ui->editSearch->clear();
    IDatabase::getInstance().searchDepartment(QString());
    refreshView();
}

void DepartmentView::onAddClicked() {
    QString name;
    if (!promptDepartmentName(QStringLiteral("新增科室"), QString(), &name)) {
        return;
    }
    QString errMsg;
    if (!IDatabase::getInstance().addDepartment(name, &errMsg)) {
        QMessageBox::warning(this, QStringLiteral("新增科室失败"), errMsg);
        return;
    }
    refreshView();
}

void DepartmentView::onEditClicked() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.departmentSelection() || !db.departmentSelection()->currentIndex().isValid()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要修改的科室。"));
        return;
    }
    const int row = db.departmentSelection()->currentIndex().row();
    const QString oldName = db.departmentTabModel()->record(row).value(QStringLiteral("NAME")).toString();

    QString newName;
    if (!promptDepartmentName(QStringLiteral("修改科室"), oldName, &newName)) {
        return;
    }
    QString errMsg;
    if (!db.updateCurrentDepartment(newName, &errMsg)) {
        QMessageBox::warning(this, QStringLiteral("修改科室失败"), errMsg);
        return;
    }
    refreshView();
}

void DepartmentView::onDeleteClicked() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.departmentSelection() || !db.departmentSelection()->currentIndex().isValid()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要删除的科室。"));
        return;
    }
    const int row = db.departmentSelection()->currentIndex().row();
    const QString deptName = db.departmentTabModel()->record(row).value(QStringLiteral("NAME")).toString();
    const auto reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除科室 \"%1\" 吗？").arg(deptName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }
    QString errMsg;
    if (!db.deleteCurrentDepartment(&errMsg)) {
        QMessageBox::warning(this, QStringLiteral("删除科室失败"), errMsg);
        return;
    }
    refreshView();
}
