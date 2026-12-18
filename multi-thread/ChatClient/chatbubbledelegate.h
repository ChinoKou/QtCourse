#ifndef CHATBUBBLEDELEGATE_H
#define CHATBUBBLEDELEGATE_H

#include <QStyledItemDelegate>

class ChatBubbleDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    enum MessageKind {
        KindSystem = 0,
        KindBroadcast = 1,
        KindPrivate = 2,
        KindError = 3
    };

    enum Roles {
        RoleKind = Qt::UserRole + 1,
        RoleSender = Qt::UserRole + 2,
        RoleTarget = Qt::UserRole + 3,
        RoleText = Qt::UserRole + 4,
        RoleTimestamp = Qt::UserRole + 5,
        RoleIsMine = Qt::UserRole + 6
    };

    explicit ChatBubbleDelegate(QObject* parent = nullptr);

    void setDarkTheme(bool dark);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    QColor avatarColorForName(const QString& name) const;
    bool m_dark = false;
};

#endif
