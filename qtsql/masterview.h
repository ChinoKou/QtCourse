#ifndef MASTERVIEW_H
#define MASTERVIEW_H

#include <QMainWindow>
#include <QString>

class QAction;
class QLabel;
class QToolBar;
class QWidget;
class LoginView;
class WelcomeView;
class PatientView;
class PatientEditView;

QT_BEGIN_NAMESPACE
namespace Ui {
class MasterView;
}
QT_END_NAMESPACE

class MasterView : public QMainWindow {
    Q_OBJECT

public:
    explicit MasterView(const QString& dbPath = QString(), QWidget* parent = nullptr);
    ~MasterView() override;

public slots:
    void goLoginView();
    void goWelcomeView();
    void goPatientView();
    void goPatientEditView(int rowNo);
    void goPreviousView();
    void onStackedWidgetCurrentChanged(int index);

private:
    static QString revealSecret(const char* encoded);
    void initToolBar();
    void initDatabaseConnection(const QString& dbPath);
    void pushWidgetToStackView(QWidget* widget);
    void updateNavigationState();

    Ui::MasterView* ui;
    QToolBar* m_toolBar = nullptr;
    QAction* m_actBack = nullptr;
    QAction* m_actLogout = nullptr;
    QLabel* m_navLabel = nullptr;
    QLabel* m_userBadgeLabel = nullptr;
    QLabel* m_dbStatusLabel = nullptr;
    QLabel* m_authorLabel = nullptr;
    LoginView* m_loginView = nullptr;
    WelcomeView* m_welcomeView = nullptr;
    PatientView* m_patientView = nullptr;
    PatientEditView* m_patientEditView = nullptr;
};

#endif
