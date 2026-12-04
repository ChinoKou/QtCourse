#ifndef HISTORYVIEW_H
#define HISTORYVIEW_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class HistoryView;
}
QT_END_NAMESPACE

class HistoryView : public QWidget {
    Q_OBJECT

public:
    explicit HistoryView(QWidget* parent = nullptr);
    ~HistoryView() override;

    void refreshView();

private slots:
    void onSearchClicked();
    void onResetClicked();

private:
    Ui::HistoryView* ui;
};

#endif
