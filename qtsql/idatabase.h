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

    QSqlTableModel* patientTabModel() const;
    QItemSelectionModel* patientSelection() const;

private:
    explicit IDatabase(QObject* parent = nullptr);
    ~IDatabase() override;

    bool executeSqlResource(const QString& resourcePath, QString* errorMessage);
    bool verifySchema(QString* errorMessage);
    bool initPatientModel(QString* errorMessage);

    QString m_connectionName;
    QString m_dbPath;
    QString m_lastError;
    bool m_connected = false;
    QSqlTableModel* m_patientTabModel = nullptr;
    QItemSelectionModel* m_patientSelection = nullptr;
};

#endif
