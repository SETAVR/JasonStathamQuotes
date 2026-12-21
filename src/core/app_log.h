/**************************************************************************
 * Журнал действий пользователя и ошибок приложения.
 *************************************************************************/
#ifndef APP_LOG_H
#define APP_LOG_H
#include <QString>

namespace AppLog {
QString filePath();
// Добавляем время и описание операции в конец файла actions.log.
void write(const QString &message);
}
#endif
