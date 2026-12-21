#include "quote_filter_model.h"

// Для алфавитной сортировки учитываем правила локали и игнорируем регистр.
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
// При каждом изменении текста определяем категорию заново по длине строки.
bool QuoteFilterModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    // Индекс относится к исходному списку, даже если на экране уже действует фильтр.
    const auto text = sourceModel()->index(row, 0, parent).data().toString();
    const bool shortQuote = text.size() <= SHORT_QUOTE_LENGTH;
    return text.contains(m_query, Qt::CaseInsensitive)
        && (m_category == All || (m_category == Short && shortQuote)
            || (m_category == Long && !shortQuote));
}
