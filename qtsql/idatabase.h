#ifndef IDATABASE_H
#define IDATABASE_H

#include <QObject>
#include <QSqlDatabase>
#include <QString>

class QItemSelectionModel;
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

private:
    explicit IDatabase(QObject* parent = nullptr);
    ~IDatabase() override;

    static QString hashPassword(const QString& plainPassword);
    bool executeSqlResource(const QString& resourcePath, QString* errorMessage);
    bool verifySchema(QString* errorMessage);
    bool initPatientModel(QString* errorMessage);

    QString m_connectionName;
    QString m_dbPath;
    QString m_lastError;
    QString m_currentUserId;
    QString m_currentUserFullName;
    QString m_currentUserName;
    bool m_connected = false;
    QSqlTableModel* m_patientTabModel = nullptr;
    QItemSelectionModel* m_patientSelection = nullptr;
};

#endif
