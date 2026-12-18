#include "sessiondelegate.h"

#include <QFontMetrics>
#include <QPainter>

SessionCardDelegate::SessionCardDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void SessionCardDelegate::setDarkTheme(bool dark) {
    m_dark = dark;
}

void SessionCardDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect cardRect = option.rect.adjusted(4, 3, -4, -3);
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool hovered = option.state.testFlag(QStyle::State_MouseOver);

    const QColor cardBg = selected
                              ? (m_dark ? QColor(0x1E, 0x1B, 0x4B) : QColor(0xEE, 0xF2, 0xFF))
                              : hovered
                                    ? (m_dark ? QColor(0x1E, 0x29, 0x3B) : QColor(0xF1, 0xF5, 0xF9))
                                    : (m_dark ? QColor(0x11, 0x18, 0x27) : QColor(0xFF, 0xFF, 0xFF));
    const QColor borderCol = selected
                                 ? (m_dark ? QColor(0x81, 0x8C, 0xF8) : QColor(0x4F, 0x46, 0xE5))
                                 : (m_dark ? QColor(0x1F, 0x29, 0x37) : QColor(0xE2, 0xE8, 0xF0));

    painter->setPen(QPen(borderCol, 1));
    painter->setBrush(cardBg);
    painter->drawRoundedRect(cardRect, 10, 10);

    const QString username = index.data(RoleUsername).toString();
    const QString endpoint = index.data(RoleEndpoint).toString();
    const QString threadTag = index.data(RoleThreadTag).toString();
    const int rxCount = index.data(RoleRxCount).toInt();
    const int txCount = index.data(RoleTxCount).toInt();
    const bool auth = index.data(RoleAuthenticated).toBool();

    const QRect avatarRect(cardRect.left() + 12, cardRect.top() + (cardRect.height() - 34) / 2, 34, 34);
    painter->setPen(Qt::NoPen);
    painter->setBrush(auth ? QColor(0x4F, 0x46, 0xE5) : QColor(0x64, 0x74, 0x8B));
    painter->drawEllipse(avatarRect);

    painter->setPen(Qt::white);
    QFont avatarFont = option.font;
    avatarFont.setBold(true);
    avatarFont.setPointSizeF(avatarFont.pointSizeF() * 1.0);
    painter->setFont(avatarFont);
    const QString initial = username.isEmpty() ? QStringLiteral("?") : username.left(1).toUpper();
    painter->drawText(avatarRect, Qt::AlignCenter, initial);

    const QRect dotRect(avatarRect.right() - 9, avatarRect.bottom() - 9, 10, 10);
    painter->setBrush(auth ? QColor(0x10, 0xB9, 0x81) : QColor(0xF5, 0x9E, 0x0B));
    painter->setPen(QPen(cardBg, 2));
    painter->drawEllipse(dotRect);

    const int textLeft = avatarRect.right() + 12;
    const int badgeWidth = 112;
    const QRect titleRect(textLeft, cardRect.top() + 8, cardRect.right() - textLeft - badgeWidth - 10, 22);
    const QRect subRect(textLeft, cardRect.top() + 31, cardRect.right() - textLeft - badgeWidth - 10, 20);

    QFont titleFont = option.font;
    titleFont.setBold(true);
    painter->setFont(titleFont);
    painter->setPen(m_dark ? QColor(0xF8, 0xFA, 0xFC) : QColor(0x0F, 0x17, 0x2A));
    const QFontMetrics titleFm(titleFont);
    painter->drawText(titleRect, Qt::AlignVCenter | Qt::AlignLeft, titleFm.elidedText(username, Qt::ElideRight, titleRect.width()));

    QFont subFont = option.font;
    subFont.setPointSizeF(qMax(8.0, subFont.pointSizeF() - 1.0));
    painter->setFont(subFont);
    painter->setPen(m_dark ? QColor(0x94, 0xA3, 0xB8) : QColor(0x64, 0x74, 0x8B));
    const QFontMetrics subFm(subFont);
    painter->drawText(subRect, Qt::AlignVCenter | Qt::AlignLeft, subFm.elidedText(QStringLiteral("%1  |  收:%2 发:%3").arg(endpoint).arg(rxCount).arg(txCount), Qt::ElideRight, subRect.width()));

    const QRect chipRect(cardRect.right() - badgeWidth - 8, cardRect.top() + (cardRect.height() - 24) / 2, badgeWidth, 24);
    painter->setPen(QPen(m_dark ? QColor(0x31, 0x2E, 0x81) : QColor(0xC7, 0xD2, 0xFE), 1));
    painter->setBrush(m_dark ? QColor(0x1E, 0x1B, 0x4B) : QColor(0xEE, 0xF2, 0xFF));
    painter->drawRoundedRect(chipRect, 12, 12);
    painter->setPen(m_dark ? QColor(0xA5, 0xB4, 0xFC) : QColor(0x43, 0x38, 0xCA));
    painter->drawText(chipRect, Qt::AlignCenter, QStringLiteral("线程 %1").arg(threadTag));

    painter->restore();
}

QSize SessionCardDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    Q_UNUSED(index);
    const QFontMetrics fm(option.font);
    return QSize(option.rect.width(), qMax(62, fm.height() * 2 + 28));
}
