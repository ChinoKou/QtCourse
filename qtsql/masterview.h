#ifndef MASTERVIEW_H
#define MASTERVIEW_H

#include <QMainWindow>
#include <QString>

class QAction;
class QButtonGroup;
class QLabel;
class QToolBar;
class QWidget;
class LoginView;
class WelcomeView;
class PatientView;
class PatientEditView;
class DepartmentView;
class DoctorView;
class HistoryView;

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
    void goDepartmentView();
    void goDoctorView();
    void goHistoryView();
    void goPreviousView();
    void onStackedWidgetCurrentChanged(int index);
    void onToggleDarkTheme(bool dark);
    void applyColorScheme(Qt::ColorScheme scheme);

private:
    static QString revealSecret(const char* encoded);
    void initToolBar();
    void initSideBar();
    void initDatabaseConnection(const QString& dbPath);
    void pushWidgetToStackView(QWidget* widget);
    void switchModuleView(QWidget* targetView);
    void updateNavigationState();

    Ui::MasterView* ui;
    QToolBar* m_toolBar = nullptr;
    QAction* m_actBack = nullptr;
    QAction* m_actTheme = nullptr;
    QAction* m_actLogout = nullptr;
    QLabel* m_navLabel = nullptr;
    QLabel* m_dbPillLabel = nullptr;
    QLabel* m_userBadgeLabel = nullptr;
    QLabel* m_dbStatusLabel = nullptr;
    QLabel* m_authorLabel = nullptr;
    QButtonGroup* m_navGroup = nullptr;
    LoginView* m_loginView = nullptr;
    WelcomeView* m_welcomeView = nullptr;
    PatientView* m_patientView = nullptr;
    PatientEditView* m_patientEditView = nullptr;
    DepartmentView* m_departmentView = nullptr;
    DoctorView* m_doctorView = nullptr;
    HistoryView* m_historyView = nullptr;
};

#endif
