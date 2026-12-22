# Запуск в Linux

[Скачать сборку Linux x86_64 (TAR.GZ)](https://github.com/SETAVR/JasonStathamQuotes/releases/download/v1.3.1/JasonStathamQuotes-linux-v1.3.1.tar.gz). Распакуйте архив целиком.

Откройте терминал в папке приложения и запустите программу.

```sh
chmod +x JasonStathamQuotes run.sh
./JasonStathamQuotes
```

Также можно запустить `./run.sh`. Оставьте библиотеки в подкаталоге lib, а плагины в plugins.

Проверяемая платформа: Ubuntu 22.04 x86_64, X11. Библиотеки Qt и плагины включены в дистрибутив. Нужны системные библиотеки графического окружения X11, OpenGL и glibc (обычная настольная Ubuntu). Qt SDK устанавливать не требуется.

В минимальной Ubuntu установите системные зависимости:

```sh
sudo apt install libglib2.0-0 libxcb-randr0 libxcb-shape0 libxcb-shm0 libxcb-sync1 libxcb-xfixes0 libxcb-render0 libxcb-xkb1 libegl1 libopengl0 libgl1 libfontconfig1 libdbus-1-3 libx11-xcb1 libxcb-cursor0 libxkbcommon-x11-0 libxcb-xinerama0 libxcb-icccm4 libxcb-keysyms1 libxcb-image0 libxcb-render-util0 ca-certificates
```
