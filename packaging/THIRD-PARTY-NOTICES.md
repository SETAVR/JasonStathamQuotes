# Компоненты дистрибутива

Приложение использует динамические библиотеки Qt 6.8.3 (Qt Core, GUI, Widgets, Network, SQL и плагины). Тексты лицензий Qt и включённых в Qt Base компонентов находятся в `licenses/`.

Qt доступен на условиях LGPL v3; исходники используемой версии: https://download.qt.io/archive/qt/6.8/6.8.3/submodules/ и https://code.qt.io/cgit/qt/qtbase.git/tag/?h=v6.8.3 . Сведения о компонентах и лицензиях: https://doc.qt.io/qt-6.8/licenses-used-in-qt.html . Динамические библиотеки поставляются отдельно от EXE и могут быть заменены совместимыми версиями.

Windows-дистрибутив также содержит Microsoft Visual C++ Runtime из каталога Redist MSVC. Эти компоненты принадлежат Microsoft и распространяются согласно условиям Visual Studio. Системные библиотеки ОС не являются частью исходного кода проекта.
