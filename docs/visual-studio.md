# Visual Studio и запуск EXE

## Готовая программа

Скачайте Windows-архив [релиза v1.2](https://github.com/SETAVR/JasonStathamQuotes/releases/tag/v1.2) и распакуйте целиком. Запустите `bin/JasonStathamQuotes.exe`. В локальной папке проекта тот же дистрибутив находится в `dist/windows/`. DLL и каталог plugins должны оставаться рядом согласно структуре архива. Устанавливать Qt или Visual Studio для готового дистрибутива не требуется.

## Подготовка решения

Нужны Visual Studio 2022/2026 с компонентами «Разработка классических приложений на C++», MSVC x64, Windows SDK и CMake, а также Qt 6.8.3 MSVC x64 (Widgets, Network, Sql, Test).

В нашей папке лабораторных Qt уже находится в `../2/.tools/Qt/6.8.3/msvc2022_64`. Запустите двойным щелчком `Prepare-VisualStudio.cmd` либо из PowerShell:

```powershell
.\tools\prepare-vs.ps1
```

На другом компьютере передайте свой Qt: `Prepare-VisualStudio.cmd C:\Qt\6.8.3\msvc2022_64`. В PowerShell доступен также вариант:

```powershell
.\tools\prepare-vs.ps1 -QtDir C:/Qt/6.8.3/msvc2022_64
```

CMD-файл работает без изменения политики PowerShell. Сценарий находит установленную Visual Studio через vswhere, генерирует настоящее решение MSBuild и собирает Release. Изменять системный PATH не требуется.

1. Откройте `out/vs/JasonStathamQuotes.sln` или `.slnx` (формат зависит от версии CMake/Visual Studio).
2. Выберите **Release** и **x64**. Стартовый проект — **JasonStathamQuotes**.
3. **Ctrl+Shift+B** — сборка; **Ctrl+F5** — запуск; **F5** — запуск с отладчиком.
4. Собранный EXE находится в `out/vs/Release/`. После сборки windeployqt копирует необходимые Qt-библиотеки и плагины в этот каталог.

## Открытие папки как CMake-проекта

В Visual Studio выберите **Файл → Открыть → Папка** и папку `сквозной`. На нашем компьютере доступен локальный пресет `windows-local`. Он хранит путь к Qt в игнорируемом `CMakeUserPresets.json`.

На другом компьютере задайте QTDIR для MSVC-комплекта Qt и выберите общий пресет `windows-msvc`. После конфигурации выберите цель `JasonStathamQuotes.exe` и запустите её. Исходники одинаковы для CMake-проекта и решения MSBuild.

## Если IDE не открывается

После обновления Visual Studio установщик может потребовать перезагрузку компьютера. Выполните её самостоятельно, сохранив свою работу. Это требование установленной IDE; EXE-дистрибутив работает отдельно. Если не найден cl.exe или CMake, проверьте компоненты C++ в Visual Studio Installer; комплект MinGW не подходит для MSVC.
