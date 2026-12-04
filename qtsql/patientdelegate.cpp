#include "patientdelegate.h"

#include <QComboBox>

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
