#include "idatabase.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QItemSelectionModel>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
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

    if (!verifySchema(errorMessage) || !initPatientModel(errorMessage)) {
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

    QSqlQuery insertQuery(database());
    insertQuery.prepare(QStringLiteral("INSERT INTO User (ID, FULLNAME, USERNAME, PASSWORD) VALUES (:id, :fullName, :userName, :password);"));
    insertQuery.bindValue(QStringLiteral(":id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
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
