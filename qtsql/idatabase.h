#ifndef IDATABASE_H
#define IDATABASE_H

#include <QList>
#include <QObject>
#include <QPair>
#include <QSqlDatabase>
#include <QString>

class QItemSelectionModel;
class QSqlQueryModel;
class QSqlRelationalTableModel;
class QSqlTableModel;

class IDatabase : public QObject {
    Q_OBJECT

public:
    static IDatabase& getInstance();

    IDatabase(const IDatabase&) = delete;
    IDatabase& operator=(const IDatabase&) = delete;

    bool initDatabase(const QString& dbPath = QString(), QString* errorMessage = nullptr);
    bool isConnected() const;
    QString lastError() const;
    QString databasePath() const;
    QSqlDatabase database() const;
    int countTableRows(const QString& tableName) const;

    QString userLogin(const QString& userName, const QString& password);
    bool registerUser(const QString& fullName, const QString& userName, const QString& password, QString* errorMessage = nullptr);
    void logoutUser();
    QString currentUserId() const;
    QString currentUserFullName() const;
    QString currentUserName() const;

    QSqlTableModel* patientTabModel() const;
    QItemSelectionModel* patientSelection() const;
    bool searchPatient(const QString& keyword);
    bool deleteCurrentPatient(QString* deletedName = nullptr, QString* errorMessage = nullptr);
    int addNewPatient();
    bool submitPatientEdit(QString* errorMessage = nullptr);
    void revertPatientEdit();
    bool isIdCardDuplicate(const QString& idCard, const QString& excludeId) const;

    QSqlTableModel* departmentTabModel() const;
    QItemSelectionModel* departmentSelection() const;
    bool searchDepartment(const QString& keyword);
    bool addDepartment(const QString& name, QString* errorMessage = nullptr);
    bool updateCurrentDepartment(const QString& name, QString* errorMessage = nullptr);
    bool deleteCurrentDepartment(QString* errorMessage = nullptr);
    QList<QPair<QString, QString>> listDepartments() const;

    QSqlRelationalTableModel* doctorTabModel() const;
    QItemSelectionModel* doctorSelection() const;
    bool searchDoctor(const QString& keyword);
    bool addDoctor(const QString& employeeNo, const QString& name, const QString& departmentId, QString* errorMessage = nullptr);
    bool updateCurrentDoctor(const QString& employeeNo, const QString& name, const QString& departmentId, QString* errorMessage = nullptr);
    bool deleteCurrentDoctor(QString* errorMessage = nullptr);

    QSqlQueryModel* historyQueryModel() const;
    bool searchHistory(const QString& keyword);
    bool recordHistory(const QString& eventText, const QString& userIdOverride = QString());

private:
    explicit IDatabase(QObject* parent = nullptr);
    ~IDatabase() override;

    static QString hashPassword(const QString& plainPassword);
    bool executeSqlResource(const QString& resourcePath, QString* errorMessage);
    bool verifySchema(QString* errorMessage);
    bool initPatientModel(QString* errorMessage);
    bool initDepartmentModel(QString* errorMessage);
    bool initDoctorModel(QString* errorMessage);
    bool initHistoryModel(QString* errorMessage);

    QString m_connectionName;
    QString m_dbPath;
    QString m_lastError;
    QString m_currentUserId;
    QString m_currentUserFullName;
    QString m_currentUserName;
    bool m_connected = false;
    QSqlTableModel* m_patientTabModel = nullptr;
    QItemSelectionModel* m_patientSelection = nullptr;
    QSqlTableModel* m_departmentTabModel = nullptr;
    QItemSelectionModel* m_departmentSelection = nullptr;
    QSqlRelationalTableModel* m_doctorTabModel = nullptr;
    QItemSelectionModel* m_doctorSelection = nullptr;
    QSqlQueryModel* m_historyQueryModel = nullptr;
};

#endif
