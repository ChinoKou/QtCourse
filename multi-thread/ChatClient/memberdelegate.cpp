#include "memberdelegate.h"

#include <QFontMetrics>
#include <QPainter>
#include <QVector>

MemberDelegate::MemberDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void MemberDelegate::setDarkTheme(bool dark) {
    m_dark = dark;
}

void MemberDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect cardRect = option.rect.adjusted(4, 2, -4, -2);
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool hovered = option.state.testFlag(QStyle::State_MouseOver);

    const QColor cardBg = selected
                              ? (m_dark ? QColor(0x2E, 0x10, 0x65) : QColor(0xF5, 0xF3, 0xFF))
                              : hovered
                                    ? (m_dark ? QColor(0x1E, 0x29, 0x3B) : QColor(0xF1, 0xF5, 0xF9))
                                    : (m_dark ? QColor(0x11, 0x18, 0x27) : QColor(0xFF, 0xFF, 0xFF));
    const QColor borderCol = selected
                                 ? (m_dark ? QColor(0xA8, 0x55, 0xF7) : QColor(0x7C, 0x3A, 0xED))
                                 : (m_dark ? QColor(0x1F, 0x29, 0x37) : QColor(0xE2, 0xE8, 0xF0));

    painter->setPen(QPen(borderCol, 1));
    painter->setBrush(cardBg);
    painter->drawRoundedRect(cardRect, 10, 10);

    const QString username = index.data(RoleUsername).toString();
    const bool isSelf = index.data(RoleIsSelf).toBool();

    static const QVector<QColor> palette = {
        QColor(0x4F, 0x46, 0xE5),
        QColor(0x02, 0x84, 0xC7),
        QColor(0x0D, 0x94, 0x88),
        QColor(0x7C, 0x3A, 0xED),
        QColor(0xD9, 0x77, 0x06),
        QColor(0xE1, 0x1D, 0x48),
    };
    const QColor avatarBg = palette.at(static_cast<int>(qHash(username) % static_cast<size_t>(palette.size())));

    const QRect avatarRect(cardRect.left() + 10, cardRect.top() + (cardRect.height() - 30) / 2, 30, 30);
    painter->setPen(Qt::NoPen);
    painter->setBrush(avatarBg);
    painter->drawEllipse(avatarRect);

    painter->setPen(Qt::white);
    QFont avatarFont = option.font;
    avatarFont.setBold(true);
    painter->setFont(avatarFont);
    painter->drawText(avatarRect, Qt::AlignCenter, username.isEmpty() ? QStringLiteral("?") : username.left(1).toUpper());

    const QRect dotRect(avatarRect.right() - 8, avatarRect.bottom() - 8, 9, 9);
    painter->setBrush(QColor(0x10, 0xB9, 0x81));
    painter->setPen(QPen(cardBg, 2));
    painter->drawEllipse(dotRect);

    const int textLeft = avatarRect.right() + 10;
    const QRect titleRect(textLeft, cardRect.top() + 6, cardRect.right() - textLeft - 10, 20);
    const QRect subRect(textLeft, cardRect.top() + 26, cardRect.right() - textLeft - 10, 18);

    QFont titleFont = option.font;
    titleFont.setBold(true);
    painter->setFont(titleFont);
    painter->setPen(m_dark ? QColor(0xF8, 0xFA, 0xFC) : QColor(0x0F, 0x17, 0x2A));
    const QFontMetrics titleFm(titleFont);
    const QString titleText = isSelf ? QStringLiteral("%1 (我)").arg(username) : username;
    painter->drawText(titleRect, Qt::AlignVCenter | Qt::AlignLeft, titleFm.elidedText(titleText, Qt::ElideRight, titleRect.width()));

    QFont subFont = option.font;
    subFont.setPointSizeF(qMax(8.0, subFont.pointSizeF() - 1.5));
    painter->setFont(subFont);
    painter->setPen(selected
                        ? (m_dark ? QColor(0xD8, 0xB4, 0xFE) : QColor(0x6D, 0x28, 0xD9))
                        : (m_dark ? QColor(0x94, 0xA3, 0xB8) : QColor(0x64, 0x74, 0x8B)));
    painter->drawText(subRect, Qt::AlignVCenter | Qt::AlignLeft, isSelf ? QStringLiteral("当前登录账号") : (selected ? QStringLiteral("私聊模式已选中") : QStringLiteral("点击发起私聊")));

    painter->restore();
}

QSize MemberDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    Q_UNUSED(index);
    const QFontMetrics fm(option.font);
    return QSize(option.rect.width(), qMax(52, fm.height() * 2 + 20));
}
