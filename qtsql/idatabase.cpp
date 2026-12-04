#include "idatabase.h"

#include <QCoreApplication>
#include <QFile>
#include <QItemSelectionModel>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QStringList>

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

bool IDatabase::initDatabase(const QString& dbPath, QString* errorMessage) {
    m_connected = false;
    m_lastError.clear();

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
