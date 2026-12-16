# Правила проекта SortLab (C++20 / Qt 6)

## 1. Окружение, стек и цели сборки
- Язык: C++20 (`CMAKE_CXX_STANDARD 20`, без расширений компилятора).
- Инструменты на машине:
  - Visual Studio: `C:\MSVS\vsproduct` (MSVC 14.52, CMake 4.3.1, Ninja 1.13.2).
  - Qt 6 (64-bit): `C:/Qt/6.12.1/msvc2022_64`.
- **КРИТИЧНО — только x64:** По умолчанию в PATH может подхватываться `Hostx86\x86\cl.exe`, который несовместим с 64-битным Qt. Перед любой конфигурацией или сборкой обязательно активируй 64-битное окружение VS через `VsDevCmd.bat` (`Launch-VsDevShell.ps1` падает из-за закрытого COM-доступа к реестру VS):
  `cmd /c '"C:\MSVS\vsproduct\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 -no_logo && <команда>'`
  (проверка: `where cl` должен вести в `Hostx64\x64\cl.exe`).
- Обязательные флаги MSVC: `/utf-8` (кириллица в UI и отчётах), `/W4` (без `/WX` на стороннем коде). Сохраняй переносимость под GCC/Clang.
- Модули Qt 6: `Widgets`, `Svg`, `Concurrent` (обязательны). `Multimedia` подключать через `find_package(Qt6 QUIET COMPONENTS Multimedia)` с макросом `SORTLAB_HAS_MULTIMEDIA` (на этой машине `Qt6::Multimedia` установлен и находится; при отсутствии — вывести `message(WARNING ...)` и использовать Windows fallback на `winmm.lib` или безопасную заглушку). `Qt6::Charts` НЕ использовать — графики рисуются на `QPainter`.
- Тесты: GoogleTest через `FetchContent` версии **v1.15.2 или новее** (обязательно для совместимости с CMake 4.3.1, который отклоняет `cmake_minimum_required < 3.5`). Никакой глобальной установки в систему.
- 4 цели CMake:
  1. `sortlab_core` (STATIC, чистый C++20, БЕЗ зависимостей от Qt)
  2. `sortlab_tests` (GoogleTest, тестирует `sortlab_core` и бенчмаркер)
  3. `sortlab_cli` (консольный бенчмаркер, БЕЗ зависимостей от Qt)
  4. `sortlab_gui` (Qt 6 приложение, линкуется с `sortlab_core`)

## 2. Архитектурные инварианты
- **Полная изоляция ядра:** В `src/core/` и `src/benchmark/` ЗАПРЕЩЕНО подключать заголовки `<Q...>` (Qt). Только чистый C++20 + STL.
- **Запрет `std::sort` внутри исследуемых алгоритмов:** `<algorithm>` (`std::sort`, `std::stable_sort`) допустим ТОЛЬКО в юнит-тестах как эталон и в обёртках `StdSortBaseline` / `StdStableSortBaseline` для бенчмарка.
- **Два раздельных режима прогона:**
  - *Visual mode:* алгоритм передаёт события (`Compare`, `Swap`, `Write`, `SetPivot`, `SetRange`, `MarkSorted`, `HighlightLine`) в обратимый `EventLog` (шаг назад за O(1)).
  - *Benchmark mode:* запись событий полностью отключена (шаблонный параметр или нулевой наблюдатель), замер времени через `std::chrono::steady_clock` строго вокруг сортировки.
- **Устойчивость и отрицательные числа:** Базовый элемент `SortItem { int value; int originalIndex; }`. Counting Sort и Radix Sort обязаны корректно работать с отрицательными числами и сохранять устойчивость.
- **Учёт памяти:** Реализовать `MemoryTracker` / отслеживающий аллокатор для подсчёта `peakExtraBytes` (буферы Merge/Counting/Radix/TimSort vs in-place Quick/Heap/Shell).
- **Многопоточность в GUI:** Бенчмарки выполняются в фоновом потоке с атомарной отменой (`std::atomic<bool>`) и пер-алгоритмным таймаутом для квадратичных сортировок. GUI никогда не зависает.
- **Внешние данные:** Справочник и вопросы викторины хранятся в `resources/data/*.json` (чтение из `data/` рядом с `.exe` с fallback на `.qrc`), векторные спрайты (конус, пингвин, матрёшка, книга) — в `resources/sprites/*.svg` через `.qrc`.

## 3. Структура директорий
- `src/core/` — типы (`SortItem`, `SortMetrics`, `SortEvent`), `MemoryTracker`, `EventLog`, `ArrayGenerator`, `ISortAlgorithm`, 15 алгоритмов + 2 STL-эталона.
- `src/benchmark/` — `BenchmarkEngine`, таймауты, `ComplexityFitter` (МНК + R^2), `ReportExporter` (CSV + HTML).
- `src/cli/` — консольный бенчмаркер (`main.cpp`).
- `src/gui/` — `MainWindow`, `renderers/` (`ISortRenderer`: Bars, Sprites, Scatter), `RaceWidget`, `ChartWidget`, `AudioEngine`, `ImageSortWidget`, `LearnWidget`.
- `resources/` — `sprites/*.svg`, `data/*.json`, `resources.qrc`.
- `packaging/` — скрипт релизной сборки `package_release.ps1` с `windeployqt`.
- `tests/` — модульные тесты GoogleTest.

## 4. Сборка, проверка и Git
- После каждого логического этапа:
  1. Собери все цели под x64 (`cmake --build build`).
  2. Прогони все тесты (`ctest --test-dir build --output-on-failure`).
  3. Проверь `git status` — в коммит не должны попадать `build/`, `.vs/`, `SortLab_Release/`, временные файлы.
  4. Сделай коммит в формате Conventional Commits (`feat(core): ...`, `feat(gui): ...`, `test: ...`).
- **Git push:** НЕ выполняй `git push` сам — после коммита выведи короткий отчёт (что сделано, сколько тестов прошло) и команду `git push -u origin main`.
- **Экономия контекста:** Не выводи в чат целиком файлы длиннее 40 строк и длинные логи сборки — показывай только ошибки или краткую сводку.