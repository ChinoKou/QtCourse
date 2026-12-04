#ifndef MASTERVIEW_H
#define MASTERVIEW_H

#include <QMainWindow>
#include <QString>

class QLabel;

QT_BEGIN_NAMESPACE
namespace Ui {
class MasterView;
}
QT_END_NAMESPACE

class MasterView : public QMainWindow {
    Q_OBJECT

public:
    explicit MasterView(QWidget* parent = nullptr);
    ~MasterView() override;

private:
    static QString revealSecret(const char* encoded);

    Ui::MasterView* ui;
    QLabel* m_authorLabel = nullptr;
};

#endif
