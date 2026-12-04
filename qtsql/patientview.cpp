#include "patientview.h"

#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QTableView>

#include "idatabase.h"
#include "patientdelegate.h"
#include "ui_patientview.h"

PatientView::PatientView(QWidget* parent) : QWidget(parent), ui(new Ui::PatientView) {
    ui->setupUi(this);

    IDatabase& db = IDatabase::getInstance();
    QSqlTableModel* model = db.patientTabModel();
    QItemSelectionModel* selection = db.patientSelection();
    if (model && selection) {
        ui->tableView->setModel(model);
        ui->tableView->setSelectionModel(selection);
        ui->tableView->setFocusPolicy(Qt::NoFocus);
        ui->tableView->setAlternatingRowColors(true);
        ui->tableView->verticalHeader()->setVisible(false);
        ui->tableView->verticalHeader()->setDefaultSectionSize(38);
        ui->tableView->setColumnHidden(model->fieldIndex(QStringLiteral("ID")), true);
        const int sexCol = model->fieldIndex(QStringLiteral("SEX"));
        if (sexCol >= 0) {
            ui->tableView->setItemDelegateForColumn(sexCol, new SexDelegate(ui->tableView));
        }
        ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        ui->tableView->horizontalHeader()->setStretchLastSection(true);

        connect(selection, &QItemSelectionModel::currentRowChanged, this, &PatientView::updateActionStates);
        connect(selection, &QItemSelectionModel::selectionChanged, this, &PatientView::updateActionStates);
    }

    connect(ui->btnSearch, &QPushButton::clicked, this, &PatientView::onSearchClicked);
    connect(ui->editSearch, &QLineEdit::returnPressed, this, &PatientView::onSearchClicked);
    connect(ui->btnReset, &QPushButton::clicked, this, &PatientView::onResetClicked);
    connect(ui->btnAdd, &QPushButton::clicked, this, &PatientView::onAddClicked);
    connect(ui->btnDelete, &QPushButton::clicked, this, &PatientView::onDeleteClicked);
    connect(ui->btnEdit, &QPushButton::clicked, this, &PatientView::onEditClicked);
    connect(ui->tableView, &QTableView::doubleClicked, this, &PatientView::onEditClicked);

    refreshView();
}

PatientView::~PatientView() {
    delete ui;
}

void PatientView::refreshView() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.isConnected() || !db.patientTabModel()) {
        ui->labelResultInfo->setText(QStringLiteral("数据库未连接，无法显示患者列表。"));
        ui->btnAdd->setEnabled(false);
        ui->btnSearch->setEnabled(false);
        ui->btnReset->setEnabled(false);
        updateActionStates();
        return;
    }

    ui->btnAdd->setEnabled(true);
    ui->btnSearch->setEnabled(true);
    ui->btnReset->setEnabled(true);

    const int count = db.patientTabModel()->rowCount();
    if (count == 0) {
        ui->labelResultInfo->setText(QStringLiteral("未找到符合条件的患者记录（0 条），请调整查询条件或添加新记录。"));
    }
    else {
        ui->labelResultInfo->setText(QStringLiteral("共显示 %1 条患者记录").arg(count));
    }
    updateActionStates();
}

void PatientView::updateActionStates() {
    IDatabase& db = IDatabase::getInstance();
    const bool hasRow = db.isConnected() && db.patientSelection() && db.patientSelection()->currentIndex().isValid() && db.patientTabModel() && db.patientTabModel()->rowCount() > 0;
    ui->btnDelete->setEnabled(hasRow);
    ui->btnEdit->setEnabled(hasRow);
}

void PatientView::onSearchClicked() {
    if (!IDatabase::getInstance().searchPatient(ui->editSearch->text())) {
        QMessageBox::warning(this, QStringLiteral("查询失败"), IDatabase::getInstance().lastError());
    }
    refreshView();
}

void PatientView::onResetClicked() {
    ui->editSearch->clear();
    IDatabase::getInstance().searchPatient(QString());
    refreshView();
}

void PatientView::onAddClicked() {
    emit goPatientEditView(-1);
}

void PatientView::onDeleteClicked() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.patientSelection() || !db.patientSelection()->currentIndex().isValid()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要删除的患者记录。"));
        return;
    }

    const int row = db.patientSelection()->currentIndex().row();
    const QString name = db.patientTabModel()->record(row).value(QStringLiteral("NAME")).toString();
    const auto reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除患者 \"%1\" 的档案记录吗？该操作不可撤销。").arg(name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    QString errMsg;
    if (!db.deleteCurrentPatient(nullptr, &errMsg)) {
        QMessageBox::critical(this, QStringLiteral("删除失败"), errMsg);
        return;
    }
    refreshView();
}

void PatientView::onEditClicked() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.patientSelection() || !db.patientSelection()->currentIndex().isValid()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要修改的患者记录。"));
        return;
    }
    emit goPatientEditView(db.patientSelection()->currentIndex().row());
}
