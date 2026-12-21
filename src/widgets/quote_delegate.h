/**************************************************************************
 * QuoteDelegate управляет редактированием одной цитаты в списке.
 *************************************************************************/
#ifndef QUOTE_DELEGATE_H
#define QUOTE_DELEGATE_H

#include <QStyledItemDelegate>

// Делегат переносит текст между моделью и редактором и отклоняет пустую правку.
class QuoteDelegate : public QStyledItemDelegate
{
public:
    explicit QuoteDelegate(QObject *parent = nullptr);
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;
};

#endif
