#ifndef APP_LOG_H
#define APP_LOG_H
#include <QString>

// Журнал действий в пользовательском каталоге, отдельно от исходников и EXE.
namespace AppLog {
QString filePath();
void write(const QString &message);
}
#endif
