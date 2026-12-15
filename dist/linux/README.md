# Запуск в Linux

Распакуйте архив полностью. В терминале из его каталога:

```sh
chmod +x run.sh bin/JasonStathamQuotes
./run.sh
```

Проверяемая платформа: Ubuntu 22.04 x86_64, X11. Библиотеки Qt и плагины включены в дистрибутив. Нужны системные библиотеки графического окружения X11, OpenGL и glibc (обычная настольная Ubuntu). Qt SDK устанавливать не требуется.

В минимальной Ubuntu установите системные зависимости:

```sh
sudo apt install libxcb-cursor0 libxkbcommon-x11-0 libxcb-xinerama0 libegl1 libopengl0 libxcb-icccm4 libxcb-keysyms1 libxcb-image0 libxcb-render-util0
```
