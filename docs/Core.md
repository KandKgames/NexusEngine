# Nexus Engine 0.1 — ядро

Этап 1. Библиотека C++20 с примером приложения. Корень репозитория служит корнем NexusEngine.
Лицензия MIT распространяется на код проекта. У зависимостей собственные лицензии в third_party.

## Быстрый запуск на этом компьютере

Из PowerShell в корне проекта

```powershell
.\build\NexusSample.exe
.\build\NexusSample.exe --window 180
.\build\NexusSample.exe --headless 120
```

Первая команда открывает окно 960×540 до Esc или закрытия. Вторая завершает работу
через 180 шагов (около 3 секунд). GLFW создаёт окно без графического контекста.
Область окна пока пустая. В заголовке меняются номер шага и координата X.
Третья команда выполняет симуляцию без окна и ожидания реального времени.
При скорости 1 единица/с через 120 шагов ожидается `[INFO][Core] ticks=120 x=2.00`.
Журнал Nexus.log дополняется в текущей рабочей директории.

Локальная пересборка и тесты — `.\tools\build-local.ps1`. Скрипт использует
уже установленный в .tools переносимый LLVM-MinGW, CMake и Ninja. Этот каталог
игнорируется Git. В новом клоне используйте стандартную сборку ниже.

## Сборка из исходников

Нужны Git, CMake 3.22+, компилятор и стандартная библиотека C++20 с jthread и stop_token.
Подойдут современные MSVC, GCC или Clang с соответствующей библиотекой.
Для Linux с GLFW нужны пакеты разработки X11 и Wayland, например на Ubuntu
libx11-dev, libxrandr-dev, libxinerama-dev, libxcursor-dev, libxi-dev,
libwayland-dev, libxkbcommon-dev, wayland-protocols и pkg-config.
Для сборки только с X11 добавьте -DGLFW_BUILD_WAYLAND=OFF.
На macOS нужны инструменты разработчика Xcode.

```sh
git submodule update --init --recursive
cmake -S . -B build-native -DCMAKE_BUILD_TYPE=Debug
cmake --build build-native --config Debug --parallel
ctest --test-dir build-native -C Debug --output-on-failure
```

В Visual Studio пример лежит в build-native/Debug/NexusSample.exe, в одноконфигурационных
сборках Ninja или Make — в build-native/NexusSample (на Windows с расширением .exe).
Для серверной сборки без оконных зависимостей

```sh
cmake -S . -B build-server -DNEXUS_WINDOW=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-server --config Release --parallel
ctest --test-dir build-server -C Release --output-on-failure
```

В этом режиме запускайте пример с --headless N. Ключ -DBUILD_TESTING=OFF исключает GoogleTest.
Зависимости закреплены как Git submodules — GLFW 3.4 и GoogleTest 1.15.2.
Формат кода задаёт .clang-format. Для Ninja и Make CMake генерирует compile_commands.json.
При использовании системного LLVM пример проверки — `clang-tidy -p build-native samples/main.cpp`.
При кросс-компиляции clang-tidy нужны target и пути системных заголовков целевой платформы.

## Файлы

```text
CMakeLists.txt
engine/
  core/      Application.hpp/.cpp, Time.hpp, Log.hpp, Memory.hpp, Events.hpp, Jobs.hpp/.cpp
  platform/  Window.hpp/.cpp
  math/      Math.hpp
  ecs/       World.hpp
  assets/    ResourceManager.hpp
samples/     main.cpp
tests/       Tests.cpp
third_party/ glfw/, googletest/
tools/       build-local.ps1
```

## Архитектура и ограничения

- Приложение линкуется с Nexus::Core. Наследник Application реализует fixedUpdate и status.
  Один экземпляр рассчитан на один запуск. Окно и цикл принадлежат главному потоку.
  Time использует steady_clock и шаг 1/60 с. Задержки свыше 250 мс обрезаются.
- World хранит по таблице на набор типов. Столбцы компонентов непрерывны, у каждого
  свой vector. Идентификатор состоит из индекса и поколения по 32 бита, локален для мира.
  Удаление заполняет дырку последней строкой. Порядок обхода не гарантирован.
  Компоненты — копируемые standard-layout типы с тривиальным копированием. Для флага
  используйте структуру с bool внутри. Структурные операции во время each отклоняются.
  Сохраните ID и примените изменения после обхода. Указатели get после изменений
  запрашивайте заново. Мир и события обслуживаются одним потоком.
- Системы — функции, вызывающие each. В samples/main.cpp система движения обновляет
  Transform по Velocity, а подписчик на Second выводит состояние. Подписку нужно
  хранить, освобождение последней копии отключает обработчик. Рассылка синхронная.
- Math использует правую систему координат, радианы, векторы-столбцы и T × R × S.
  Mat4::point рассчитан на аффинные преобразования.
- Для временных данных есть Arena, для блоков разных размеров Pool из std::pmr.
  FreeList хранит фиксированное число объектов. Выделение O(1), проверяемое освобождение O(N).
  Эти аллокаторы требуют внешней синхронизации при совместном использовании.
- Jobs распределяет задачи по очередям, работник забирает свои с конца и чужие с начала.
  Очереди защищены общим мьютексом. При разрушении пул завершает задачи. Не ждите
  результатов из того же пула внутри задания. Завершайте задания до уничтожения захваченных объектов.
- ResourceManager загружает байты через Jobs. Храните handle, чтобы повторно использовать
  запрос. handle->get() блокируется до готовности и возвращает пустой указатель при ошибке
  чтения. Для опроса используйте wait_for. collect удаляет устаревшие ключи кэша.
  Декодеров, GPU-ресурсов и горячей перезагрузки в этом этапе нет.

## Чеклист этапа 1

- [x] Сборка CMake, GLFW, цикл приложения, режим без окна
- [x] Журнал с категориями и уровнями, время, память
- [x] Вектор, матрица, кватернион, Transform, Ray и AABB
- [x] ECS, изменение архетипов и система движения
- [x] События, пул задач и базовая асинхронная загрузка файлов
- [x] GoogleTest и проверка вывода примера через CTest
