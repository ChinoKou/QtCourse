#ifndef SESSIONDELEGATE_H
#define SESSIONDELEGATE_H

#include <QStyledItemDelegate>

class SessionCardDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    enum Roles {
        RoleUsername = Qt::UserRole + 1,
        RoleEndpoint = Qt::UserRole + 2,
        RoleThreadTag = Qt::UserRole + 3,
        RoleRxCount = Qt::UserRole + 4,
        RoleTxCount = Qt::UserRole + 5,
        RoleAuthenticated = Qt::UserRole + 6
    };

    explicit SessionCardDelegate(QObject* parent = nullptr);

    void setDarkTheme(bool dark);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    bool m_dark = false;
};

#endif
