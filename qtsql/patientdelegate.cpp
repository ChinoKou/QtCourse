#include "patientdelegate.h"

#include <QApplication>
#include <QComboBox>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionViewItem>

SexDelegate::SexDelegate(QObject* parent) : QStyledItemDelegate(parent) {
}

QString SexDelegate::displayText(const QVariant& value, const QLocale& locale) const {
    Q_UNUSED(locale);
    bool ok = false;
    const int sexCode = value.toInt(&ok);
    if (!ok) {
        return value.toString();
    }
    return sexCode == 1 ? QStringLiteral("男") : QStringLiteral("女");
}

void SexDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    opt.state &= ~QStyle::State_HasFocus;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
    opt.text.clear();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

    const bool isMale = (index.data(Qt::EditRole).toInt() == 1);
    const QString label = isMale ? QStringLiteral("男") : QStringLiteral("女");
    const QColor bg = isMale ? QColor(QStringLiteral("#E0F2FE")) : QColor(QStringLiteral("#FCE7F3"));
    const QColor fg = isMale ? QColor(QStringLiteral("#0369A1")) : QColor(QStringLiteral("#BE185D"));

    const int pillW = 42;
    const int pillH = 22;
    const QRect pillRect(
        opt.rect.x() + (opt.rect.width() - pillW) / 2,
        opt.rect.y() + (opt.rect.height() - pillH) / 2,
        pillW,
        pillH);

    painter->setPen(Qt::NoPen);
    painter->setBrush(bg);
    painter->drawRoundedRect(pillRect, 11, 11);

    QFont f = opt.font;
    f.setBold(true);
    painter->setFont(f);
    painter->setPen(fg);
    painter->drawText(pillRect, Qt::AlignCenter, label);

    painter->restore();
}

QWidget* SexDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    Q_UNUSED(option);
    Q_UNUSED(index);
    auto* combo = new QComboBox(parent);
    combo->addItem(QStringLiteral("女"), 0);
    combo->addItem(QStringLiteral("男"), 1);
    return combo;
}

void SexDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    auto* combo = qobject_cast<QComboBox*>(editor);
    if (!combo) {
        return;
    }
    const int sexCode = index.data(Qt::EditRole).toInt();
    const int idx = combo->findData(sexCode);
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

void SexDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    auto* combo = qobject_cast<QComboBox*>(editor);
    if (!combo || !model) {
        return;
    }
    model->setData(index, combo->currentData(), Qt::EditRole);
}
