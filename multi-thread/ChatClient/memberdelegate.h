#ifndef MEMBERDELEGATE_H
#define MEMBERDELEGATE_H

#include <QStyledItemDelegate>

class MemberDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    enum Roles {
        RoleUsername = Qt::UserRole,
        RoleIsSelf = Qt::UserRole + 1
    };

    explicit MemberDelegate(QObject* parent = nullptr);

    void setDarkTheme(bool dark);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    bool m_dark = false;
};

#endif
