/**************************************************************************
 * Запуск библиотеки цитат Джейсона Стейтема.
 *************************************************************************/
#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    // Эти имена определяют каталоги данных и настроек ещё до открытия окна.
    QCoreApplication::setOrganizationName("University");
    QCoreApplication::setApplicationName("JasonStathamQuotes");
    MainWindow window;
    window.show();
    return app.exec();
}
