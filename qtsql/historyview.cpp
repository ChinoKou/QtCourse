#include "historyview.h"

#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlQueryModel>
#include <QTableView>

#include "idatabase.h"
#include "ui_historyview.h"

HistoryView::HistoryView(QWidget* parent) : QWidget(parent), ui(new Ui::HistoryView) {
    ui->setupUi(this);

    IDatabase& db = IDatabase::getInstance();
    if (QSqlQueryModel* model = db.historyQueryModel()) {
        ui->tableView->setModel(model);
        ui->tableView->setFocusPolicy(Qt::NoFocus);
        ui->tableView->setAlternatingRowColors(true);
        ui->tableView->verticalHeader()->setVisible(false);
        ui->tableView->verticalHeader()->setDefaultSectionSize(38);
        ui->tableView->setColumnHidden(0, true);
        ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        ui->tableView->horizontalHeader()->setStretchLastSection(true);
    }

    connect(ui->btnSearch, &QPushButton::clicked, this, &HistoryView::onSearchClicked);
    connect(ui->editSearch, &QLineEdit::returnPressed, this, &HistoryView::onSearchClicked);
    connect(ui->btnReset, &QPushButton::clicked, this, &HistoryView::onResetClicked);
    connect(ui->btnRefresh, &QPushButton::clicked, this, &HistoryView::refreshView);

    refreshView();
}

HistoryView::~HistoryView() {
    delete ui;
}

void HistoryView::refreshView() {
    IDatabase& db = IDatabase::getInstance();
    if (!db.isConnected() || !db.historyQueryModel()) {
        ui->labelResultInfo->setText(QStringLiteral("数据库未连接，无法查询操作日志。"));
        ui->btnSearch->setEnabled(false);
        ui->btnReset->setEnabled(false);
        ui->btnRefresh->setEnabled(false);
        return;
    }

    db.searchHistory(ui->editSearch->text());
    ui->btnSearch->setEnabled(true);
    ui->btnReset->setEnabled(true);
    ui->btnRefresh->setEnabled(true);

    const int count = db.historyQueryModel()->rowCount();
    if (count == 0) {
        ui->labelResultInfo->setText(QStringLiteral("未找到符合条件的操作记录（0 条）。"));
    }
    else {
        ui->labelResultInfo->setText(QStringLiteral("共查询到 %1 条操作记录").arg(count));
    }
}

void HistoryView::onSearchClicked() {
    if (!IDatabase::getInstance().searchHistory(ui->editSearch->text())) {
        QMessageBox::warning(this, QStringLiteral("查询失败"), IDatabase::getInstance().lastError());
    }
    refreshView();
}

void HistoryView::onResetClicked() {
    ui->editSearch->clear();
    IDatabase::getInstance().searchHistory(QString());
    refreshView();
}
