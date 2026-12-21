/**************************************************************************
 * QuoteFilterModel отбирает цитаты по тексту и длине.
 *************************************************************************/
#ifndef QUOTE_FILTER_MODEL_H
#define QUOTE_FILTER_MODEL_H
#include <QSortFilterProxyModel>

// Прокси хранит условия фильтрации. Порядок строк в исходной модели сохраняется.
class QuoteFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    enum Category { All, Short, Long };
    static constexpr int SHORT_QUOTE_LENGTH = 60;
    explicit QuoteFilterModel(QObject *parent = nullptr);
    void setQuery(const QString &query);
    void setCategory(Category category);
protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
private:
    QString m_query;
    Category m_category = All;
};
#endif
