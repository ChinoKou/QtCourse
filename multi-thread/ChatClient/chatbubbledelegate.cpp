#include "chatbubbledelegate.h"

#include <QFontMetrics>
#include <QPainter>
#include <QVector>

ChatBubbleDelegate::ChatBubbleDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void ChatBubbleDelegate::setDarkTheme(bool dark) {
    m_dark = dark;
}

QColor ChatBubbleDelegate::avatarColorForName(const QString& name) const {
    static const QVector<QColor> palette = {
        QColor(0x4F, 0x46, 0xE5),
        QColor(0x02, 0x84, 0xC7),
        QColor(0x0D, 0x94, 0x88),
        QColor(0x7C, 0x3A, 0xED),
        QColor(0xD9, 0x77, 0x06),
        QColor(0xE1, 0x1D, 0x48),
    };
    const size_t idx = qHash(name) % static_cast<size_t>(palette.size());
    return palette.at(static_cast<int>(idx));
}

void ChatBubbleDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const int kind = index.data(RoleKind).toInt();
    const QString sender = index.data(RoleSender).toString();
    const QString target = index.data(RoleTarget).toString();
    const QString text = index.data(RoleText).toString();
    const QString timestamp = index.data(RoleTimestamp).toString();
    const bool isMine = index.data(RoleIsMine).toBool();

    const QRect itemRect = option.rect;
    if (kind == KindSystem || kind == KindError) {
        QFont pillFont = option.font;
        pillFont.setPointSizeF(qMax(8.5, pillFont.pointSizeF() - 0.5));
        painter->setFont(pillFont);
        const QFontMetrics fm(pillFont);
        const QString fullText = timestamp.isEmpty() ? text : QStringLiteral("%1  %2").arg(timestamp, text);
        const int maxWidth = qMax(180, itemRect.width() - 64);
        const QRect textBounds = fm.boundingRect(QRect(0, 0, maxWidth - 28, 1000), Qt::TextWordWrap, fullText);
        const int pillW = qMin(maxWidth, textBounds.width() + 28);
        const int pillH = textBounds.height() + 12;
        const QRect pillRect(itemRect.left() + (itemRect.width() - pillW) / 2,
                             itemRect.top() + (itemRect.height() - pillH) / 2,
                             pillW,
                             pillH);

        const bool isErr = (kind == KindError);
        const QColor bg = isErr
                              ? (m_dark ? QColor(0x45, 0x0A, 0x0A) : QColor(0xFE, 0xF2, 0xF2))
                              : (m_dark ? QColor(0x1E, 0x29, 0x3B) : QColor(0xE2, 0xE8, 0xF0));
        const QColor fg = isErr
                              ? (m_dark ? QColor(0xFC, 0xA5, 0xA5) : QColor(0xB9, 0x1C, 0x1C))
                              : (m_dark ? QColor(0x94, 0xA3, 0xB8) : QColor(0x47, 0x55, 0x69));

        painter->setPen(Qt::NoPen);
        painter->setBrush(bg);
        painter->drawRoundedRect(pillRect, 12, 12);
        painter->setPen(fg);
        painter->drawText(pillRect.adjusted(14, 6, -14, -6), Qt::AlignCenter | Qt::TextWordWrap, fullText);
        painter->restore();
        return;
    }

    const int marginX = 12;
    const int avatarSize = 34;
    const int gap = 10;
    const int maxBubbleW = qBound(200, static_cast<int>(itemRect.width() * 0.68), 580);

    QFont metaFont = option.font;
    metaFont.setPointSizeF(qMax(8.0, metaFont.pointSizeF() - 1.0));
    metaFont.setBold(true);
    const QFontMetrics metaFm(metaFont);

    QFont bodyFont = option.font;
    const QFontMetrics bodyFm(bodyFont);

    const bool isPrivate = (kind == KindPrivate);
    QString metaText;
    if (isPrivate) {
        metaText = isMine
                       ? QStringLiteral("私聊 -> %1 · %2").arg(target, timestamp)
                       : QStringLiteral("%1 私聊 · %2").arg(sender, timestamp);
    }
    else {
        metaText = isMine
                       ? QStringLiteral("我 · %1").arg(timestamp)
                       : QStringLiteral("%1 · %2").arg(sender, timestamp);
    }

    const int padX = 14;
    const int padY = 10;
    const int metaW = metaFm.horizontalAdvance(metaText);
    const QRect wrappedText = bodyFm.boundingRect(QRect(0, 0, maxBubbleW - padX * 2, 10000), Qt::TextWordWrap, text);
    const int bubbleW = qBound(qMin(maxBubbleW, metaW + padX * 2), qMax(wrappedText.width(), metaW) + padX * 2, maxBubbleW);
    const int bubbleH = wrappedText.height() + padY * 2;
    const int metaH = metaFm.height() + 4;

    if (isMine) {
        const int bubbleRight = itemRect.right() - marginX;
        const QRect metaRect(bubbleRight - qMax(bubbleW, metaW), itemRect.top() + 6, qMax(bubbleW, metaW), metaH);
        const QRect bubbleRect(bubbleRight - bubbleW, metaRect.bottom() + 2, bubbleW, bubbleH);

        painter->setFont(metaFont);
        painter->setPen(isPrivate
                            ? (m_dark ? QColor(0xD8, 0xB4, 0xFE) : QColor(0x6D, 0x28, 0xD9))
                            : (m_dark ? QColor(0x94, 0xA3, 0xB8) : QColor(0x64, 0x74, 0x8B)));
        painter->drawText(metaRect, Qt::AlignRight | Qt::AlignVCenter, metaText);

        const QColor bubbleBg = isPrivate
                                    ? (m_dark ? QColor(0x6D, 0x28, 0xD9) : QColor(0x7C, 0x3A, 0xED))
                                    : (m_dark ? QColor(0x4F, 0x46, 0xE5) : QColor(0x4F, 0x46, 0xE5));
        painter->setPen(Qt::NoPen);
        painter->setBrush(bubbleBg);
        painter->drawRoundedRect(bubbleRect, 13, 13);

        painter->setFont(bodyFont);
        painter->setPen(Qt::white);
        painter->drawText(bubbleRect.adjusted(padX, padY, -padX, -padY), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, text);
    }
    else {
        const QRect avatarRect(itemRect.left() + marginX, itemRect.top() + 10, avatarSize, avatarSize);
        painter->setPen(Qt::NoPen);
        painter->setBrush(avatarColorForName(sender));
        painter->drawEllipse(avatarRect);

        QFont avatarFont = option.font;
        avatarFont.setBold(true);
        painter->setFont(avatarFont);
        painter->setPen(Qt::white);
        painter->drawText(avatarRect, Qt::AlignCenter, sender.isEmpty() ? QStringLiteral("?") : sender.left(1).toUpper());

        const int contentLeft = avatarRect.right() + gap;
        const QRect metaRect(contentLeft, itemRect.top() + 6, itemRect.right() - contentLeft - marginX, metaH);
        const QRect bubbleRect(contentLeft, metaRect.bottom() + 2, bubbleW, bubbleH);

        painter->setFont(metaFont);
        painter->setPen(isPrivate
                            ? (m_dark ? QColor(0xD8, 0xB4, 0xFE) : QColor(0x6D, 0x28, 0xD9))
                            : (m_dark ? QColor(0x94, 0xA3, 0xB8) : QColor(0x64, 0x74, 0x8B)));
        painter->drawText(metaRect, Qt::AlignLeft | Qt::AlignVCenter, metaText);

        const QColor bubbleBg = isPrivate
                                    ? (m_dark ? QColor(0x2E, 0x10, 0x65) : QColor(0xF5, 0xF3, 0xFF))
                                    : (m_dark ? QColor(0x1E, 0x29, 0x3B) : QColor(0xFF, 0xFF, 0xFF));
        const QColor bubbleBorder = isPrivate
                                        ? (m_dark ? QColor(0x93, 0x33, 0xEA) : QColor(0xC4, 0xB5, 0xFD))
                                        : (m_dark ? QColor(0x33, 0x41, 0x55) : QColor(0xE2, 0xE8, 0xF0));
        painter->setPen(QPen(bubbleBorder, 1));
        painter->setBrush(bubbleBg);
        painter->drawRoundedRect(bubbleRect, 13, 13);

        painter->setFont(bodyFont);
        painter->setPen(m_dark ? QColor(0xF1, 0xF5, 0xF9) : QColor(0x0F, 0x17, 0x2A));
        painter->drawText(bubbleRect.adjusted(padX, padY, -padX, -padY), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, text);
    }

    painter->restore();
}

QSize ChatBubbleDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const int kind = index.data(RoleKind).toInt();
    const QString text = index.data(RoleText).toString();
    const QString timestamp = index.data(RoleTimestamp).toString();
    const int viewWidth = qMax(320, option.rect.width());

    if (kind == KindSystem || kind == KindError) {
        QFont pillFont = option.font;
        pillFont.setPointSizeF(qMax(8.5, pillFont.pointSizeF() - 0.5));
        const QFontMetrics fm(pillFont);
        const QString fullText = timestamp.isEmpty() ? text : QStringLiteral("%1  %2").arg(timestamp, text);
        const int maxWidth = qMax(180, viewWidth - 64);
        const QRect textBounds = fm.boundingRect(QRect(0, 0, maxWidth - 28, 1000), Qt::TextWordWrap, fullText);
        return QSize(viewWidth, textBounds.height() + 22);
    }

    const int maxBubbleW = qBound(200, static_cast<int>(viewWidth * 0.68), 580);
    QFont metaFont = option.font;
    metaFont.setPointSizeF(qMax(8.0, metaFont.pointSizeF() - 1.0));
    metaFont.setBold(true);
    const QFontMetrics metaFm(metaFont);
    const QFontMetrics bodyFm(option.font);
    const QRect wrappedText = bodyFm.boundingRect(QRect(0, 0, maxBubbleW - 28, 10000), Qt::TextWordWrap, text);
    const int totalH = 6 + metaFm.height() + 6 + wrappedText.height() + 20 + 8;
    return QSize(viewWidth, qMax(64, totalH));
}
