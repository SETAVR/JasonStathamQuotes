#include "quote_delegate.h"

#include <QLineEdit>

QuoteDelegate::QuoteDelegate(QObject *parent) : QStyledItemDelegate(parent)
{
}

// Редактор принадлежит представлению и освобождается им.
QWidget *QuoteDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                    const QModelIndex &) const
{
    return new QLineEdit(parent);
}

// Перед началом правки переносим текст из модели в редактор.
void QuoteDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    if (auto *lineEdit = qobject_cast<QLineEdit *>(editor))
        lineEdit->setText(index.data(Qt::EditRole).toString());
}

// Сохраняем только непустую правку в ту модель, которую передало представление.
void QuoteDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                const QModelIndex &index) const
{
    if (auto *lineEdit = qobject_cast<QLineEdit *>(editor)) {
        // Убираем пробелы только для проверки. В модель записываем исходный текст.
        if (!lineEdit->text().trimmed().isEmpty()) model->setData(index, lineEdit->text(), Qt::EditRole);
    }
}

// Размещаем редактор в прямоугольнике строки с учётом текущего размера списка.
void QuoteDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                        const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}
