#include "idatabase.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QItemSelectionModel>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QSqlRelation>
#include <QSqlRelationalTableModel>
#include <QSqlTableModel>
#include <QStringList>
#include <QUuid>

IDatabase& IDatabase::getInstance() {
    static IDatabase instance;
    return instance;
}

IDatabase::IDatabase(QObject* parent) : QObject(parent), m_connectionName(QStringLiteral("hospital_sqlite")) {
}

IDatabase::~IDatabase() {
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::database(m_connectionName).close();
    }
}

QString IDatabase::hashPassword(const QString& plainPassword) {
    return QString::fromLatin1(QCryptographicHash::hash(plainPassword.toUtf8(), QCryptographicHash::Sha256).toHex());
}

bool IDatabase::initDatabase(const QString& dbPath, QString* errorMessage) {
    m_connected = false;
    m_lastError.clear();
    logoutUser();

    delete m_patientSelection;
    m_patientSelection = nullptr;
    delete m_patientTabModel;
    m_patientTabModel = nullptr;
    delete m_departmentSelection;
    m_departmentSelection = nullptr;
    delete m_departmentTabModel;
    m_departmentTabModel = nullptr;
    delete m_doctorSelection;
    m_doctorSelection = nullptr;
    delete m_doctorTabModel;
    m_doctorTabModel = nullptr;
    delete m_historyQueryModel;
    m_historyQueryModel = nullptr;

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        m_lastError = QStringLiteral("未找到 QSQLITE 数据库驱动，无法初始化 SQLite 连接。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const QString targetPath = dbPath.trimmed().isEmpty() ? (QCoreApplication::applicationDirPath() + QStringLiteral("/hospital.db")) : dbPath.trimmed();
    m_dbPath = targetPath;

    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::database(m_connectionName).close();
        QSqlDatabase::removeDatabase(m_connectionName);
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        m_lastError = QStringLiteral("无法打开数据库文件 \"%1\"：%2").arg(m_dbPath, db.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery pragmaQuery(db);
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA quick_check(1);")) || !pragmaQuery.next() || pragmaQuery.value(0).toString().compare(QStringLiteral("ok"), Qt::CaseInsensitive) != 0) {
        m_lastError = QStringLiteral("数据库文件校验失败（文件可能已损坏或格式无效）：%1").arg(pragmaQuery.lastError().text());
        db.close();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    if (!pragmaQuery.exec(QStringLiteral("PRAGMA foreign_keys = ON;"))) {
        m_lastError = QStringLiteral("启用外键约束失败：%1").arg(pragmaQuery.lastError().text());
        db.close();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery tableQuery(db);
    if (!tableQuery.exec(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%';")) || !tableQuery.next()) {
        m_lastError = QStringLiteral("读取数据库元数据失败：%1").arg(tableQuery.lastError().text());
        db.close();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    if (tableQuery.value(0).toInt() == 0) {
        if (!executeSqlResource(QStringLiteral(":/db/schema.sql"), errorMessage) || !executeSqlResource(QStringLiteral(":/db/seed.sql"), errorMessage)) {
            db.close();
            return false;
        }
    }

    if (!verifySchema(errorMessage) || !initPatientModel(errorMessage) || !initDepartmentModel(errorMessage) || !initDoctorModel(errorMessage) || !initHistoryModel(errorMessage)) {
        db.close();
        return false;
    }

    m_connected = true;
    return true;
}

bool IDatabase::executeSqlResource(const QString& resourcePath, QString* errorMessage) {
    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_lastError = QStringLiteral("无法读取内置 SQL 脚本：%1").arg(resourcePath);
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const QString script = QString::fromUtf8(file.readAll());
    const QStringList statements = script.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    QSqlDatabase db = database();
    if (!db.transaction()) {
        m_lastError = QStringLiteral("开启数据库事务失败：%1").arg(db.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery query(db);
    for (const QString& rawStmt : statements) {
        const QString stmt = rawStmt.trimmed();
        if (stmt.isEmpty()) {
            continue;
        }
        if (!query.exec(stmt)) {
            m_lastError = QStringLiteral("执行 SQL 脚本失败：%1").arg(query.lastError().text());
            db.rollback();
            if (errorMessage) {
                *errorMessage = m_lastError;
            }
            return false;
        }
    }

    if (!db.commit()) {
        m_lastError = QStringLiteral("提交数据库初始化事务失败：%1").arg(db.lastError().text());
        db.rollback();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    return true;
}

bool IDatabase::verifySchema(QString* errorMessage) {
    QSqlQuery query(database());
    if (!query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table';"))) {
        m_lastError = QStringLiteral("检查数据表结构失败：%1").arg(query.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSet<QString> existing;
    while (query.next()) {
        existing.insert(query.value(0).toString());
    }

    const QStringList required = {
        QStringLiteral("Department"),
        QStringLiteral("Doctor"),
        QStringLiteral("Patient"),
        QStringLiteral("User"),
        QStringLiteral("History")};
    QStringList missing;
    for (const QString& table : required) {
        if (!existing.contains(table)) {
            missing.append(table);
        }
    }
    if (!missing.isEmpty()) {
        m_lastError = QStringLiteral("数据库缺少必要数据表：%1").arg(missing.join(QStringLiteral(", ")));
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    return true;
}

bool IDatabase::initPatientModel(QString* errorMessage) {
    m_patientTabModel = new QSqlTableModel(this, database());
    m_patientTabModel->setTable(QStringLiteral("Patient"));
    m_patientTabModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_patientTabModel->setSort(m_patientTabModel->fieldIndex(QStringLiteral("CREATEDTIMESTAMP")), Qt::DescendingOrder);
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("ID")), Qt::Horizontal, QStringLiteral("编号"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("ID_CARD")), Qt::Horizontal, QStringLiteral("身份证号"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("NAME")), Qt::Horizontal, QStringLiteral("姓名"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("SEX")), Qt::Horizontal, QStringLiteral("性别"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("DOB")), Qt::Horizontal, QStringLiteral("出生日期"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("HEIGHT")), Qt::Horizontal, QStringLiteral("身高(cm)"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("WEIGHT")), Qt::Horizontal, QStringLiteral("体重(kg)"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("MOBILEPHONE")), Qt::Horizontal, QStringLiteral("手机号"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("AGE")), Qt::Horizontal, QStringLiteral("年龄"));
    m_patientTabModel->setHeaderData(m_patientTabModel->fieldIndex(QStringLiteral("CREATEDTIMESTAMP")), Qt::Horizontal, QStringLiteral("建档时间"));
    if (!m_patientTabModel->select()) {
        m_lastError = QStringLiteral("加载 Patient 数据模型失败：%1").arg(m_patientTabModel->lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_patientSelection = new QItemSelectionModel(m_patientTabModel, this);
    return true;
}

bool IDatabase::initDepartmentModel(QString* errorMessage) {
    m_departmentTabModel = new QSqlTableModel(this, database());
    m_departmentTabModel->setTable(QStringLiteral("Department"));
    m_departmentTabModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_departmentTabModel->setSort(m_departmentTabModel->fieldIndex(QStringLiteral("ID")), Qt::AscendingOrder);
    m_departmentTabModel->setHeaderData(m_departmentTabModel->fieldIndex(QStringLiteral("ID")), Qt::Horizontal, QStringLiteral("科室编号"));
    m_departmentTabModel->setHeaderData(m_departmentTabModel->fieldIndex(QStringLiteral("NAME")), Qt::Horizontal, QStringLiteral("科室名称"));
    if (!m_departmentTabModel->select()) {
        m_lastError = QStringLiteral("加载 Department 数据模型失败：%1").arg(m_departmentTabModel->lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_departmentSelection = new QItemSelectionModel(m_departmentTabModel, this);
    return true;
}

bool IDatabase::initDoctorModel(QString* errorMessage) {
    m_doctorTabModel = new QSqlRelationalTableModel(this, database());
    m_doctorTabModel->setTable(QStringLiteral("Doctor"));
    m_doctorTabModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    const int deptCol = m_doctorTabModel->fieldIndex(QStringLiteral("DEPARTMENT_ID"));
    m_doctorTabModel->setRelation(deptCol, QSqlRelation(QStringLiteral("Department"), QStringLiteral("ID"), QStringLiteral("NAME")));
    m_doctorTabModel->setSort(m_doctorTabModel->fieldIndex(QStringLiteral("EMPLOYEENO")), Qt::AscendingOrder);
    m_doctorTabModel->setHeaderData(m_doctorTabModel->fieldIndex(QStringLiteral("ID")), Qt::Horizontal, QStringLiteral("编号"));
    m_doctorTabModel->setHeaderData(m_doctorTabModel->fieldIndex(QStringLiteral("EMPLOYEENO")), Qt::Horizontal, QStringLiteral("工号"));
    m_doctorTabModel->setHeaderData(m_doctorTabModel->fieldIndex(QStringLiteral("NAME")), Qt::Horizontal, QStringLiteral("医生姓名"));
    m_doctorTabModel->setHeaderData(deptCol, Qt::Horizontal, QStringLiteral("所属科室"));
    if (!m_doctorTabModel->select()) {
        m_lastError = QStringLiteral("加载 Doctor 数据模型失败：%1").arg(m_doctorTabModel->lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_doctorSelection = new QItemSelectionModel(m_doctorTabModel, this);
    return true;
}

bool IDatabase::initHistoryModel(QString* errorMessage) {
    m_historyQueryModel = new QSqlQueryModel(this);
    m_connected = true;
    const bool ok = searchHistory(QString());
    m_connected = false;
    if (!ok) {
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    return true;
}

int IDatabase::countTableRows(const QString& tableName) const {
    if (!m_connected) {
        return 0;
    }
    const QStringList allowed = {
        QStringLiteral("Patient"),
        QStringLiteral("Doctor"),
        QStringLiteral("Department"),
        QStringLiteral("User"),
        QStringLiteral("History")};
    if (!allowed.contains(tableName)) {
        return 0;
    }
    QSqlQuery query(database());
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM %1;").arg(tableName)) || !query.next()) {
        return 0;
    }
    return query.value(0).toInt();
}

QString IDatabase::userLogin(const QString& userName, const QString& password) {
    if (!m_connected) {
        return QStringLiteral("databaseNotConnected");
    }

    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT ID, FULLNAME, PASSWORD FROM User WHERE USERNAME = :userName;"));
    query.bindValue(QStringLiteral(":userName"), userName.trimmed());
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return QStringLiteral("queryError");
    }
    if (!query.next()) {
        return QStringLiteral("wrongUsername");
    }

    const QString storedHash = query.value(2).toString();
    if (storedHash != hashPassword(password)) {
        return QStringLiteral("wrongPassword");
    }

    m_currentUserId = query.value(0).toString();
    m_currentUserFullName = query.value(1).toString();
    m_currentUserName = userName.trimmed();
    recordHistory(QStringLiteral("操作员 \"%1\" (%2) 登录系统").arg(m_currentUserFullName, m_currentUserName));
    return QStringLiteral("loginOK");
}

bool IDatabase::registerUser(const QString& fullName, const QString& userName, const QString& password, QString* errorMessage) {
    if (!m_connected) {
        m_lastError = QStringLiteral("数据库未连接，无法注册用户。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const QString trimmedFull = fullName.trimmed();
    const QString trimmedUser = userName.trimmed();
    if (trimmedFull.isEmpty() || trimmedUser.isEmpty() || password.isEmpty()) {
        m_lastError = QStringLiteral("姓名、用户名和密码不能为空。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (password.size() < 4) {
        m_lastError = QStringLiteral("密码长度不能少于 4 位。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery checkQuery(database());
    checkQuery.prepare(QStringLiteral("SELECT COUNT(*) FROM User WHERE USERNAME = :userName;"));
    checkQuery.bindValue(QStringLiteral(":userName"), trimmedUser);
    if (!checkQuery.exec() || !checkQuery.next()) {
        m_lastError = QStringLiteral("校验用户名失败：%1").arg(checkQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (checkQuery.value(0).toInt() > 0) {
        m_lastError = QStringLiteral("用户名 \"%1\" 已存在，请更换其他用户名。").arg(trimmedUser);
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const QString newUserId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSqlQuery insertQuery(database());
    insertQuery.prepare(QStringLiteral("INSERT INTO User (ID, FULLNAME, USERNAME, PASSWORD) VALUES (:id, :fullName, :userName, :password);"));
    insertQuery.bindValue(QStringLiteral(":id"), newUserId);
    insertQuery.bindValue(QStringLiteral(":fullName"), trimmedFull);
    insertQuery.bindValue(QStringLiteral(":userName"), trimmedUser);
    insertQuery.bindValue(QStringLiteral(":password"), hashPassword(password));
    if (!insertQuery.exec()) {
        m_lastError = QStringLiteral("创建用户失败：%1").arg(insertQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    recordHistory(QStringLiteral("注册新操作员账号：%1 (%2)").arg(trimmedFull, trimmedUser), newUserId);
    return true;
}

void IDatabase::logoutUser() {
    m_currentUserId.clear();
    m_currentUserFullName.clear();
    m_currentUserName.clear();
}

QString IDatabase::currentUserId() const {
    return m_currentUserId;
}

QString IDatabase::currentUserFullName() const {
    return m_currentUserFullName;
}

QString IDatabase::currentUserName() const {
    return m_currentUserName;
}

bool IDatabase::searchPatient(const QString& keyword) {
    if (!m_connected || !m_patientTabModel) {
        return false;
    }
    QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty()) {
        m_patientTabModel->setFilter(QString());
    }
    else {
        trimmed.replace(QLatin1Char('\''), QStringLiteral("''"));
        const QString filter = QStringLiteral("NAME LIKE '%%1%' OR ID_CARD LIKE '%%1%' OR MOBILEPHONE LIKE '%%1%'").arg(trimmed);
        m_patientTabModel->setFilter(filter);
    }
    if (!m_patientTabModel->select()) {
        m_lastError = m_patientTabModel->lastError().text();
        return false;
    }
    return true;
}

bool IDatabase::deleteCurrentPatient(QString* deletedName, QString* errorMessage) {
    if (!m_connected || !m_patientTabModel || !m_patientSelection) {
        m_lastError = QStringLiteral("数据库未连接，无法删除记录。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QModelIndex curIndex = m_patientSelection->currentIndex();
    if (!curIndex.isValid()) {
        m_lastError = QStringLiteral("请先选择一条患者记录。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const int row = curIndex.row();
    const QString name = m_patientTabModel->record(row).value(QStringLiteral("NAME")).toString();
    const QString idCard = m_patientTabModel->record(row).value(QStringLiteral("ID_CARD")).toString();
    if (deletedName) {
        *deletedName = name;
    }
    if (!m_patientTabModel->removeRow(row) || !m_patientTabModel->submitAll()) {
        m_lastError = QStringLiteral("删除患者记录失败：%1").arg(m_patientTabModel->lastError().text());
        m_patientTabModel->revertAll();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_patientTabModel->select();
    m_patientSelection->clearSelection();
    recordHistory(QStringLiteral("删除患者档案：%1（身份证：%2）").arg(name, idCard));
    return true;
}

int IDatabase::addNewPatient() {
    if (!m_connected || !m_patientTabModel) {
        return -1;
    }
    const int curRow = m_patientTabModel->rowCount();
    if (!m_patientTabModel->insertRow(curRow)) {
        m_lastError = m_patientTabModel->lastError().text();
        return -1;
    }
    const auto setField = [&](const QString& fieldName, const QVariant& value) {
        const int col = m_patientTabModel->fieldIndex(fieldName);
        if (col >= 0) {
            m_patientTabModel->setData(m_patientTabModel->index(curRow, col), value);
        }
    };
    setField(QStringLiteral("ID"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    setField(QStringLiteral("SEX"), 1);
    setField(QStringLiteral("DOB"), QStringLiteral("2000-01-01"));
    setField(QStringLiteral("HEIGHT"), 170.0);
    setField(QStringLiteral("WEIGHT"), 60.0);
    setField(QStringLiteral("AGE"), 26);
    setField(QStringLiteral("CREATEDTIMESTAMP"), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    return curRow;
}

bool IDatabase::submitPatientEdit(QString* errorMessage) {
    if (!m_connected || !m_patientTabModel) {
        m_lastError = QStringLiteral("数据库未连接，无法保存患者记录。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (!m_patientTabModel->submitAll()) {
        m_lastError = QStringLiteral("提交患者记录失败：%1").arg(m_patientTabModel->lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_patientTabModel->select();
    return true;
}

void IDatabase::revertPatientEdit() {
    if (m_patientTabModel) {
        m_patientTabModel->revertAll();
        m_patientTabModel->select();
    }
}

bool IDatabase::isIdCardDuplicate(const QString& idCard, const QString& excludeId) const {
    if (!m_connected) {
        return false;
    }
    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM Patient WHERE ID_CARD = :idCard AND ID <> :excludeId;"));
    query.bindValue(QStringLiteral(":idCard"), idCard.trimmed());
    query.bindValue(QStringLiteral(":excludeId"), excludeId.trimmed());
    if (!query.exec() || !query.next()) {
        return false;
    }
    return query.value(0).toInt() > 0;
}

QSqlTableModel* IDatabase::departmentTabModel() const {
    return m_departmentTabModel;
}

QItemSelectionModel* IDatabase::departmentSelection() const {
    return m_departmentSelection;
}

bool IDatabase::searchDepartment(const QString& keyword) {
    if (!m_connected || !m_departmentTabModel) {
        return false;
    }
    QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty()) {
        m_departmentTabModel->setFilter(QString());
    }
    else {
        trimmed.replace(QLatin1Char('\''), QStringLiteral("''"));
        m_departmentTabModel->setFilter(QStringLiteral("NAME LIKE '%%1%' OR ID LIKE '%%1%'").arg(trimmed));
    }
    if (!m_departmentTabModel->select()) {
        m_lastError = m_departmentTabModel->lastError().text();
        return false;
    }
    return true;
}

bool IDatabase::addDepartment(const QString& name, QString* errorMessage) {
    if (!m_connected || !m_departmentTabModel) {
        m_lastError = QStringLiteral("数据库未连接，无法新增科室。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        m_lastError = QStringLiteral("科室名称不能为空。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery checkQuery(database());
    checkQuery.prepare(QStringLiteral("SELECT COUNT(*) FROM Department WHERE NAME = :name;"));
    checkQuery.bindValue(QStringLiteral(":name"), trimmed);
    if (!checkQuery.exec() || !checkQuery.next()) {
        m_lastError = checkQuery.lastError().text();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (checkQuery.value(0).toInt() > 0) {
        m_lastError = QStringLiteral("科室 \"%1\" 已存在。").arg(trimmed);
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery insertQuery(database());
    insertQuery.prepare(QStringLiteral("INSERT INTO Department (ID, NAME) VALUES (:id, :name);"));
    insertQuery.bindValue(QStringLiteral(":id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    insertQuery.bindValue(QStringLiteral(":name"), trimmed);
    if (!insertQuery.exec()) {
        m_lastError = QStringLiteral("新增科室失败：%1").arg(insertQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_departmentTabModel->select();
    if (m_doctorTabModel) {
        m_doctorTabModel->select();
    }
    recordHistory(QStringLiteral("新增科室：%1").arg(trimmed));
    return true;
}

bool IDatabase::updateCurrentDepartment(const QString& name, QString* errorMessage) {
    if (!m_connected || !m_departmentTabModel || !m_departmentSelection) {
        m_lastError = QStringLiteral("数据库未连接，无法修改科室。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QModelIndex curIndex = m_departmentSelection->currentIndex();
    if (!curIndex.isValid()) {
        m_lastError = QStringLiteral("请先选择要修改的科室。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        m_lastError = QStringLiteral("科室名称不能为空。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const QSqlRecord rec = m_departmentTabModel->record(curIndex.row());
    const QString deptId = rec.value(QStringLiteral("ID")).toString();
    const QString oldName = rec.value(QStringLiteral("NAME")).toString();

    QSqlQuery checkQuery(database());
    checkQuery.prepare(QStringLiteral("SELECT COUNT(*) FROM Department WHERE NAME = :name AND ID <> :id;"));
    checkQuery.bindValue(QStringLiteral(":name"), trimmed);
    checkQuery.bindValue(QStringLiteral(":id"), deptId);
    if (!checkQuery.exec() || !checkQuery.next()) {
        m_lastError = checkQuery.lastError().text();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (checkQuery.value(0).toInt() > 0) {
        m_lastError = QStringLiteral("科室名称 \"%1\" 已被占用。").arg(trimmed);
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery updateQuery(database());
    updateQuery.prepare(QStringLiteral("UPDATE Department SET NAME = :name WHERE ID = :id;"));
    updateQuery.bindValue(QStringLiteral(":name"), trimmed);
    updateQuery.bindValue(QStringLiteral(":id"), deptId);
    if (!updateQuery.exec()) {
        m_lastError = QStringLiteral("修改科室失败：%1").arg(updateQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_departmentTabModel->select();
    if (m_doctorTabModel) {
        m_doctorTabModel->select();
    }
    recordHistory(QStringLiteral("修改科室名称：%1 -> %2").arg(oldName, trimmed));
    return true;
}

bool IDatabase::deleteCurrentDepartment(QString* errorMessage) {
    if (!m_connected || !m_departmentTabModel || !m_departmentSelection) {
        m_lastError = QStringLiteral("数据库未连接，无法删除科室。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QModelIndex curIndex = m_departmentSelection->currentIndex();
    if (!curIndex.isValid()) {
        m_lastError = QStringLiteral("请先选择要删除的科室。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QSqlRecord rec = m_departmentTabModel->record(curIndex.row());
    const QString deptId = rec.value(QStringLiteral("ID")).toString();
    const QString deptName = rec.value(QStringLiteral("NAME")).toString();

    QSqlQuery refQuery(database());
    refQuery.prepare(QStringLiteral("SELECT COUNT(*) FROM Doctor WHERE DEPARTMENT_ID = :id;"));
    refQuery.bindValue(QStringLiteral(":id"), deptId);
    if (!refQuery.exec() || !refQuery.next()) {
        m_lastError = refQuery.lastError().text();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (refQuery.value(0).toInt() > 0) {
        m_lastError = QStringLiteral("科室 \"%1\" 下仍有 %2 名在职医生，请先变更其科室后再删除。").arg(deptName).arg(refQuery.value(0).toInt());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    if (!m_departmentTabModel->removeRow(curIndex.row()) || !m_departmentTabModel->submitAll()) {
        m_lastError = QStringLiteral("删除科室失败：%1").arg(m_departmentTabModel->lastError().text());
        m_departmentTabModel->revertAll();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_departmentTabModel->select();
    m_departmentSelection->clearSelection();
    recordHistory(QStringLiteral("删除科室：%1").arg(deptName));
    return true;
}

QList<QPair<QString, QString>> IDatabase::listDepartments() const {
    QList<QPair<QString, QString>> result;
    if (!m_connected) {
        return result;
    }
    QSqlQuery query(database());
    if (query.exec(QStringLiteral("SELECT ID, NAME FROM Department ORDER BY NAME ASC;"))) {
        while (query.next()) {
            result.append(qMakePair(query.value(0).toString(), query.value(1).toString()));
        }
    }
    return result;
}

QSqlRelationalTableModel* IDatabase::doctorTabModel() const {
    return m_doctorTabModel;
}

QItemSelectionModel* IDatabase::doctorSelection() const {
    return m_doctorSelection;
}

bool IDatabase::searchDoctor(const QString& keyword) {
    if (!m_connected || !m_doctorTabModel) {
        return false;
    }
    QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty()) {
        m_doctorTabModel->setFilter(QString());
    }
    else {
        trimmed.replace(QLatin1Char('\''), QStringLiteral("''"));
        const QString filter = QStringLiteral("Doctor.NAME LIKE '%%1%' OR Doctor.EMPLOYEENO LIKE '%%1%' OR Doctor.DEPARTMENT_ID IN (SELECT ID FROM Department WHERE NAME LIKE '%%1%')").arg(trimmed);
        m_doctorTabModel->setFilter(filter);
    }
    if (!m_doctorTabModel->select()) {
        m_lastError = m_doctorTabModel->lastError().text();
        return false;
    }
    return true;
}

bool IDatabase::addDoctor(const QString& employeeNo, const QString& name, const QString& departmentId, QString* errorMessage) {
    if (!m_connected || !m_doctorTabModel) {
        m_lastError = QStringLiteral("数据库未连接，无法新增医生。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QString emp = employeeNo.trimmed();
    const QString docName = name.trimmed();
    if (emp.isEmpty() || docName.isEmpty() || departmentId.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("工号、医生姓名和所属科室均为必填项。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery checkQuery(database());
    checkQuery.prepare(QStringLiteral("SELECT COUNT(*) FROM Doctor WHERE EMPLOYEENO = :emp;"));
    checkQuery.bindValue(QStringLiteral(":emp"), emp);
    if (!checkQuery.exec() || !checkQuery.next()) {
        m_lastError = checkQuery.lastError().text();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (checkQuery.value(0).toInt() > 0) {
        m_lastError = QStringLiteral("医生工号 \"%1\" 已存在。").arg(emp);
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery insertQuery(database());
    insertQuery.prepare(QStringLiteral("INSERT INTO Doctor (ID, EMPLOYEENO, NAME, DEPARTMENT_ID) VALUES (:id, :emp, :name, :deptId);"));
    insertQuery.bindValue(QStringLiteral(":id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    insertQuery.bindValue(QStringLiteral(":emp"), emp);
    insertQuery.bindValue(QStringLiteral(":name"), docName);
    insertQuery.bindValue(QStringLiteral(":deptId"), departmentId.trimmed());
    if (!insertQuery.exec()) {
        m_lastError = QStringLiteral("新增医生失败：%1").arg(insertQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_doctorTabModel->select();
    recordHistory(QStringLiteral("新增医生：%1（工号：%2）").arg(docName, emp));
    return true;
}

bool IDatabase::updateCurrentDoctor(const QString& employeeNo, const QString& name, const QString& departmentId, QString* errorMessage) {
    if (!m_connected || !m_doctorTabModel || !m_doctorSelection) {
        m_lastError = QStringLiteral("数据库未连接，无法修改医生信息。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QModelIndex curIndex = m_doctorSelection->currentIndex();
    if (!curIndex.isValid()) {
        m_lastError = QStringLiteral("请先选择要修改的医生记录。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QString emp = employeeNo.trimmed();
    const QString docName = name.trimmed();
    if (emp.isEmpty() || docName.isEmpty() || departmentId.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("工号、医生姓名和所属科室均为必填项。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    const QString docId = m_doctorTabModel->record(curIndex.row()).value(QStringLiteral("ID")).toString();

    QSqlQuery checkQuery(database());
    checkQuery.prepare(QStringLiteral("SELECT COUNT(*) FROM Doctor WHERE EMPLOYEENO = :emp AND ID <> :id;"));
    checkQuery.bindValue(QStringLiteral(":emp"), emp);
    checkQuery.bindValue(QStringLiteral(":id"), docId);
    if (!checkQuery.exec() || !checkQuery.next()) {
        m_lastError = checkQuery.lastError().text();
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    if (checkQuery.value(0).toInt() > 0) {
        m_lastError = QStringLiteral("医生工号 \"%1\" 已被其他医生占用。").arg(emp);
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }

    QSqlQuery updateQuery(database());
    updateQuery.prepare(QStringLiteral("UPDATE Doctor SET EMPLOYEENO = :emp, NAME = :name, DEPARTMENT_ID = :deptId WHERE ID = :id;"));
    updateQuery.bindValue(QStringLiteral(":emp"), emp);
    updateQuery.bindValue(QStringLiteral(":name"), docName);
    updateQuery.bindValue(QStringLiteral(":deptId"), departmentId.trimmed());
    updateQuery.bindValue(QStringLiteral(":id"), docId);
    if (!updateQuery.exec()) {
        m_lastError = QStringLiteral("修改医生信息失败：%1").arg(updateQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_doctorTabModel->select();
    recordHistory(QStringLiteral("修改医生信息：%1（工号：%2）").arg(docName, emp));
    return true;
}

bool IDatabase::deleteCurrentDoctor(QString* errorMessage) {
    if (!m_connected || !m_doctorTabModel || !m_doctorSelection) {
        m_lastError = QStringLiteral("数据库未连接，无法删除医生。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QModelIndex curIndex = m_doctorSelection->currentIndex();
    if (!curIndex.isValid()) {
        m_lastError = QStringLiteral("请先选择要删除的医生记录。");
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    const QSqlRecord rec = m_doctorTabModel->record(curIndex.row());
    const QString docId = rec.value(QStringLiteral("ID")).toString();
    const QString docName = rec.value(QStringLiteral("NAME")).toString();
    const QString emp = rec.value(QStringLiteral("EMPLOYEENO")).toString();

    QSqlQuery delQuery(database());
    delQuery.prepare(QStringLiteral("DELETE FROM Doctor WHERE ID = :id;"));
    delQuery.bindValue(QStringLiteral(":id"), docId);
    if (!delQuery.exec()) {
        m_lastError = QStringLiteral("删除医生失败：%1").arg(delQuery.lastError().text());
        if (errorMessage) {
            *errorMessage = m_lastError;
        }
        return false;
    }
    m_doctorTabModel->select();
    m_doctorSelection->clearSelection();
    recordHistory(QStringLiteral("删除医生记录：%1（工号：%2）").arg(docName, emp));
    return true;
}

QSqlQueryModel* IDatabase::historyQueryModel() const {
    return m_historyQueryModel;
}

bool IDatabase::searchHistory(const QString& keyword) {
    if (!m_connected || !m_historyQueryModel) {
        return false;
    }
    const QString trimmed = keyword.trimmed();
    QSqlQuery query(database());
    if (trimmed.isEmpty()) {
        query.prepare(QStringLiteral(
            "SELECT h.ID, u.FULLNAME, u.USERNAME, h.EVENT, h.TIMESTAMP "
            "FROM History h LEFT JOIN User u ON h.USER_ID = u.ID "
            "ORDER BY h.TIMESTAMP DESC;"));
    }
    else {
        query.prepare(QStringLiteral(
            "SELECT h.ID, u.FULLNAME, u.USERNAME, h.EVENT, h.TIMESTAMP "
            "FROM History h LEFT JOIN User u ON h.USER_ID = u.ID "
            "WHERE h.EVENT LIKE :kw OR u.FULLNAME LIKE :kw OR u.USERNAME LIKE :kw "
            "ORDER BY h.TIMESTAMP DESC;"));
        query.bindValue(QStringLiteral(":kw"), QStringLiteral("%%1%").arg(trimmed));
    }
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    m_historyQueryModel->setQuery(std::move(query));
    m_historyQueryModel->setHeaderData(0, Qt::Horizontal, QStringLiteral("记录编号"));
    m_historyQueryModel->setHeaderData(1, Qt::Horizontal, QStringLiteral("操作员"));
    m_historyQueryModel->setHeaderData(2, Qt::Horizontal, QStringLiteral("账号"));
    m_historyQueryModel->setHeaderData(3, Qt::Horizontal, QStringLiteral("操作内容"));
    m_historyQueryModel->setHeaderData(4, Qt::Horizontal, QStringLiteral("操作时间"));
    return true;
}

bool IDatabase::recordHistory(const QString& eventText, const QString& userIdOverride) {
    if (!m_connected) {
        return false;
    }
    QString uid = userIdOverride.trimmed().isEmpty() ? m_currentUserId : userIdOverride.trimmed();
    if (uid.isEmpty()) {
        return false;
    }
    QSqlQuery query(database());
    query.prepare(QStringLiteral("INSERT INTO History (ID, USER_ID, EVENT, TIMESTAMP) VALUES (:id, :uid, :event, :ts);"));
    query.bindValue(QStringLiteral(":id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    query.bindValue(QStringLiteral(":uid"), uid);
    query.bindValue(QStringLiteral(":event"), eventText);
    query.bindValue(QStringLiteral(":ts"), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    if (m_historyQueryModel) {
        searchHistory(QString());
    }
    return true;
}

bool IDatabase::isConnected() const {
    return m_connected;
}

QString IDatabase::lastError() const {
    return m_lastError;
}

QString IDatabase::databasePath() const {
    return m_dbPath;
}

QSqlDatabase IDatabase::database() const {
    return QSqlDatabase::database(m_connectionName);
}

QSqlTableModel* IDatabase::patientTabModel() const {
    return m_patientTabModel;
}

QItemSelectionModel* IDatabase::patientSelection() const {
    return m_patientSelection;
}
