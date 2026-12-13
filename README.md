# Tunes

Аудиоплеер для рабочего стола GNOME, сфокусированный на управлении медиатекой.
Написан на C с использованием GTK 4, Libadwaita и GStreamer.

## Возможности

- Автоматическое сканирование папки «Музыка» (`~/<Музыка>` из XDG-каталогов)
  с чтением тегов через `GstDiscoverer`.
- Разделы медиатеки: **Медиатека** (Альбомы, Исполнители, Жанры) и **Треки**
  (Все треки, Любимые треки).
- Плейлисты в боковой панели: сканируются из папки «Музыка» и собственной папки
  данных; новый плейлист создаётся кнопкой «+» у подзаголовка «Плейлисты».
- Контекстное меню плейлиста (ПКМ или долгое нажатие): переименование и удаление
  (кроме «Любимых треков»).
- Стандартный плейлист **«Любимые треки»** с сердечком: треки добавляются и
  удаляются из любимых кнопкой-сердечком в строке трека и в плеер-баре, а также
  пунктом «Добавить в любимые» в меню трека.
- Пункт меню трека «Добавить в плейлисты» с выпадающим списком всех плейлистов.
- Режимы отображения: сетка и список, три уровня масштаба обложек.
- Сортировка по названию, исполнителю и году.
- Страница альбома с трек-листом.
- Встроенные обложки извлекаются из тегов и кэшируются на диск.
- Очередь воспроизведения отдельной боковой панелью с перетаскиванием треков.
- Контекстное меню трека: воспроизвести, играть далее, добавить в очередь,
  убрать из очереди, открыть альбом.
- Плеер-бар с обложкой, полосой перемотки, громкостью и размытым фоном;
  полноэкранный плеер в шторке (`AdwBottomSheet`).
- Режимы перемешивания и повтора (выкл. / вся очередь / один трек).
- Адаптивная вёрстка: при узком окне (≤ 650sp) сайдбар сворачивается,
  а плеер-бар переходит в компактный режим.

## Кэш

Данные хранятся в каталоге кэша пользователя:

- `~/.cache/tunes/library.cache` — список треков (формат GKeyFile);
- `~/.local/share/tunes/covers/` — извлечённые обложки альбомов (каталог данных,
  а не кэша: извлечение дорогое, и уборщик `~/.cache` не должен их удалять).

Кэш заполняется при сканировании и читается при следующем запуске для
мгновенного показа медиатеки до завершения фонового сканирования.

Плейлисты хранятся в формате M3U/M3U8:

- `~/.local/share/tunes/playlists/` — собственные плейлисты, созданные в
  приложении, включая стандартный `favorites.m3u8` («Любимые треки»);
- плейлисты в папке «Музыка» (`~/<Музыка>`, включая вложенные папки) также
  показываются в боковой панели.

## Сборка

### Зависимости

- компилятор с поддержкой C11 (gcc или clang);
- [Meson](https://mesonbuild.com/) и [Ninja](https://ninja-build.org/);
- библиотеки разработки:
  - `libadwaita-1` (тянет GTK 4 и GLib);
  - `gstreamer-1.0`;
  - `gstreamer-pbutils-1.0`;
  - `gdk-pixbuf-2.0`.

Установка зависимостей по дистрибутивам:

```bash
# Fedora
sudo dnf install gcc meson ninja-build \
  libadwaita-devel gstreamer1-devel gstreamer1-plugins-base-devel gdk-pixbuf2-devel

# Debian / Ubuntu
sudo apt install build-essential meson ninja-build \
  libadwaita-1-dev libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev libgdk-pixbuf-2.0-dev

# Arch Linux
sudo pacman -S gcc meson ninja \
  libadwaita gstreamer gst-plugins-base gdk-pixbuf2

# openSUSE
sudo zypper install gcc meson ninja \
  libadwaita-devel gstreamer-devel gstreamer-plugins-base-devel gdk-pixbuf-devel
```

Для воспроизведения разных форматов установите наборы плагинов GStreamer
(`gst-plugins-good`, `gst-plugins-bad`, `gst-plugins-ugly`, `gst-libav`
или соответствующие пакеты дистрибутива).

### Сборка и запуск

```bash
# Конфигурация проекта
meson setup build

# Сборка
meson compile -C build

# Запуск
./build/tunes
```

Эквивалентно через Ninja напрямую:

```bash
ninja -C build
./build/tunes
```

### Установка в систему

```bash
meson setup build --prefix=/usr/local
meson compile -C build
sudo meson install -C build
```

### Сборка Flatpak

Манифест `org.svyata.tunes.yml` собирает приложение в сандбоксе с рантаймом
`org.gnome.Platform` версии 51 (runtime и SDK указаны в манифесте).

Нужны `flatpak` и `flatpak-builder`, а также рантайм и SDK:

```bash
# Arch Linux
sudo pacman -S flatpak flatpak-builder

# Fedora
sudo dnf install flatpak flatpak-builder

# Debian / Ubuntu
sudo apt install flatpak flatpak-builder
```

Подключите репозиторий Flathub и установите рантайм со SDK:

```bash
flatpak remote-add --if-not-exists --user flathub \
  https://flathub.org/repo/flathub.flatpakrepo
flatpak install --user flathub org.gnome.Sdk//51 org.gnome.Platform//51
```

Сборка и установка для текущего пользователя:

```bash
flatpak-builder --user --install --force-clean build-flatpak org.svyata.tunes.yml
flatpak run org.svyata.tunes
```

Сборка в один переносимый файл-бандл `.flatpak`:

```bash
flatpak build-bundle ~/.local/share/flatpak/repo org.svyata.tunes.flatpak \
  org.svyata.tunes --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo
```

Установка бандла на другой машине:

```bash
flatpak install --user org.svyata.tunes.flatpak
```

### Сборка под Android

Сборка APK идёт через `pixiewood` — он генерирует Gradle-проект и собирает
зависимости (GTK, libadwaita, GStreamer) под NDK. GStreamer здесь не берётся из
системы: монорепозиторий собирается как subproject `gstreamer-full`
(см. `meson.build`).

Требуется:

- установленный `pixiewood`;
- Android Studio (даёт SDK и `jbr` — Java, совместимую с Gradle);
- Android SDK.

Пути по умолчанию и переменные окружения скрипта:

| Переменная          | Значение по умолчанию      |
|---------------------|----------------------------|
| `ANDROID_SDK`       | `/opt/android-sdk`         |
| `ANDROID_STUDIO_DIR`| `/opt/android-studio`      |
| `JAVA_HOME`         | `$ANDROID_STUDIO_DIR/jbr`  |

Сборка одной командой (архитектура `aarch64`, release):

```bash
ANDROID_SDK=/path/to/android-sdk \
ANDROID_STUDIO_DIR=/path/to/android-studio \
./build-aux/android/build-android.sh
```

Скрипт очищает `subprojects/`, `.pixiewood/` и `.buildconfig`, разворачивает
wrap-файлы GStreamer, выполняет `pixiewood prepare/generate/build`, накладывает
storage-разрешения и Java-хелпер для запроса доступа во время выполнения
(`src/android_permissions.c`).

Готовый APK:

```
.pixiewood/android/app/build/outputs/apk/release/
```

## Горячие клавиши

| Комбинация | Действие              |
|------------|-----------------------|
| `F5`, `Ctrl+R` | Обновить медиатеку |
| `Ctrl+?`   | Комбинации клавиш     |
| `Ctrl+Q`   | Выход                 |

## Структура проекта

```
src/       ядро: плеер (GStreamer), сканер тегов, кэш, модель трека, плейлисты
src/ui/    интерфейс: окно, разделы медиатеки, плейлисты, плеер-бар, очередь, меню трека
meson.build  описание сборки
```

## Лицензия

GNU General Public License v3.0 или более поздняя. См. файл [LICENSE](LICENSE).
