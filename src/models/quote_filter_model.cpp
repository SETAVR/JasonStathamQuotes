#include "quote_filter_model.h"

QuoteFilterModel::QuoteFilterModel(QObject *parent) : QSortFilterProxyModel(parent)
{
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortLocaleAware(true);
}
// Текст поиска трактуется буквально, без регулярных выражений.
void QuoteFilterModel::setQuery(const QString &query)
{
    m_query = query;
    invalidateFilter();
}
// Повторно применяем только фильтр, не меняя исходные строки.
void QuoteFilterModel::setCategory(Category category)
{
    m_category = category;
    invalidateFilter();
}
// Категория вычисляется из текста; отдельная сущность или миграция БД не нужна.
bool QuoteFilterModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const auto text = sourceModel()->index(row, 0, parent).data().toString();
    const bool shortQuote = text.size() <= SHORT_QUOTE_LENGTH;
    return text.contains(m_query, Qt::CaseInsensitive)
        && (m_category == All || (m_category == Short && shortQuote)
            || (m_category == Long && !shortQuote));
}
