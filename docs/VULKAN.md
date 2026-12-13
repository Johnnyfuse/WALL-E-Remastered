# 0.25.0 · Vulkan Preview

## Нагрузочные сцены 0.25.0

Закройте игру и откройте **Разработчик → Тест Vulkan**. Выберите от 720p до 2160p. Лаунчер откроет локальный отчёт с графиками, снимками и ссылкой на CSV. Папки тестов лежат рядом с настройками, для Steam это `%LOCALAPPDATA%\WALL-E Remastered\VulkanLab`. Для запуска готовой сборки Cargo не нужен.

Отдельный процесс на Rust использует Vulkan через wgpu. Он строит объекты процедурно, отбрасывает невидимые группы отдельно для камеры и источника света, рисует тени, движущиеся огни и искры. Он не читает игровые архивы. Для сравнения из исходников выполните команды ниже в корне репозитория. Для каждого прогона нужна новая папка. Параметр `--reference` отключает отсечение.

```powershell
cargo test --locked --release --manifest-path vulkan/Cargo.toml
cargo run --locked --release --manifest-path vulkan/Cargo.toml -- --height 1440 --out run01 --reference
cargo run --locked --release --manifest-path vulkan/Cargo.toml -- --height 1440 --out run02
```

На RTX 4070 SUPER после 24 кадров прогрева измеряли по 240 кадров сцены. Время включает ожидание GPU на каждом кадре без вывода на экран. Столбец `gpu_ms` в CSV доступен при поддержке меток времени. В таблице среднее время кадра в миллисекундах до и после отсечения. Восемь пар итоговых PNG совпали побайтно.

| Сцена | Нагрузка | 2560 × 1440 | 3840 × 2160 |
| --- | --- | ---: | ---: |
| Грузовой терминал | 111 656 объектов | 3,30 → 1,83 | 3,86 → 2,78 |
| Ночная смена | 96 огней | 5,06 → 5,11 | 10,80 → 10,86 |
| Литейный цех | 65 536 искр | 1,75 → 1,71 | 3,84 → 3,23 |
| Пиковая нагрузка | 450 805 объектов, 96 огней и 131 072 искры | 19,57 → 13,55 | 36,59 → 27,21 |

В сцене с огнями выигрыша от отсечения не видно. Результаты относятся к одной видеокарте и одному парному прогону. Игра по-прежнему использует Direct3D 9 или DXVK.

Для проверки самой игры запустите главу из панели разработчика. Через 6 секунд мод начнёт измерять интервалы между успешными вызовами Present. Строки `DevStats` в `Remastered/render.log` охватывают примерно 5 секунд или 4096 кадров. P99 показывает время, в которое укладываются 99% кадров. Счётчик `over_33ms` учитывает интервалы свыше 1000/30 мс. В замер попадают заставки, меню и перезапуски. Сравнивайте одинаковые участки с одинаковыми настройками.

### Steam · короткие замеры 0.25.0

Для контрольного запуска добавили запись каждого интервала Present в отдельной тестовой сборке. Профиль с полным набором эффектов, DXVK, RTX 4070 SUPER, 2560 × 1440, MSAA ×8, масштаб текстур ×4, лимит 120 FPS. Отсчёт ведётся от первого успешного Present, включая начало главы до прогрева DevStats.

| Эпизод | Окно, с | Кадров | FPS | P99, мс | Максимум, мс | Свыше 33,3 мс |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Песчаная буря, старт | 4–7,5 | 332 | 95,1 | 21,81 | 37,71 | 1 |
| Час пик, движение у терминала | 30–36 | 537 | 89,6 | 13,00 | 13,26 | 0 |
| Скоростной полёт, взгляд вверх у старта | 9–15 | 696 | 116,2 | 9,59 | 67,82 | 2 |

Это выборка из трёх коротких эпизодов. Для вывода о частоте рывков на полном маршруте нужны более длительные прогоны. Запись данных и захват окна также могут влиять на время кадра.

## Что изменилось в 0.24.1

В верхней панели лаунчера рядом с выбором рендерера доступно ограничение в 30, 60, 75, 90, 120, 144, 165 или 240 FPS и режим «Без лимита». По умолчанию действует 120 FPS. Выбор сохраняется отдельно от профиля графики и применяется при следующем запуске. Лимит задаёт верхнюю границу. Встроенная синхронизация игры или нехватка производительности могут снизить частоту кадров.

При загрузке мод строит уменьшенные копии карт рельефа и материалов в памяти CPU до передачи уровней текстуры драйверу. Тест на 9 размерах от 4 × 4 до 1024 × 1024 подтвердил побайтное совпадение всех 63 уровней с D3DX_FILTER_BOX, включая альфа-канал.

На RTX 4070 SUPER в Steam при 2560 × 1440, MSAA ×8, полном профиле и генерации текстур ×4 получили следующие интервалы между успешными вызовами Present.

| Сцена в Vulkan | Самая длинная пауза при старте 0.24.0 без лимита | 0.24.1 без лимита | 0.24.1 с лимитом 120 FPS |
| --- | ---: | ---: | ---: |
| Жизнь на «Аксиоме» | 2,36 с | 0,93 с | 0,87 с |
| Скрытое сокровище | 1,80 с | Без замера | 0,84 с |

В таблице приведены отдельные паузы при запуске главы. Полное время загрузки зависит и от скорости показа вступительных кадров. На «Аксиоме» с лимитом 120 FPS игра подавала в среднем 109 FPS на отрезке 10–13 с. На экране подсказки на Земле частота держалась около 119 FPS вместо всплесков выше 400 FPS. На другом оборудовании результаты могут отличаться.

## Сборка и проверка

Ветка использует существующий графический модуль Direct3D 9. Команды игры и эффекты мода передаются в системный Direct3D 9 или в [DXVK 3.2.1](https://github.com/doitsujin/dxvk/releases/tag/v3.2.1). Логика игры и игровые архивы остаются прежними.

Для сборки нужны Windows x64, Rust stable x64 MSVC с Cargo, Visual Studio Build Tools с MSVC для x86 и x64, Windows SDK, .NET Framework с WPF и системный tar.exe. Выполните в PowerShell из корня репозитория следующие команды.

```powershell
git switch experimental/vulkan
.\build.ps1
.\tests\VulkanSmoke.ps1
```

Установщик появится в `build\WALL-E-Vulkan-Preview-Setup.exe`. Ссылки на стабильную версию в README ведут к обычной сборке без переключателя. Скрипт сборки скачивает архив DXVK с GitHub, проверяет SHA-256 архива и библиотеки x32 и встраивает её в лаунчер. Для работы DXVK не требуется скачивать DLL отдельно. [Лицензия DXVK](PLAYER-GUIDE.md#dxvk-321)

1. Установите тестовую сборку в папку с WALL-E.exe. В лаунчере нажмите **DirectX 9**. Появится надпись **Vulkan · тест**.
2. Запустите игру. Лаунчер проверит создание устройства и вывод кадра в отдельном 32-разрядном процессе. Если проверка завершится ошибкой или за 20 секунд не вернёт результат, сеанс продолжится в DirectX 9.
3. В `Remastered\render.log` найдите последнюю запись `Backend=` и следующую за ней `Device created`. Запись `Backend=Vulkan DXVK=3.2.1` означает, что мод выбрал DXVK. Запись `Backend=Direct3D9 fallback=1` означает возврат к системному Direct3D 9.
4. Если игра закрывается или изображение неверное, выберите DirectX 9 вручную. Проверка запуска не гарантирует совместимость полноэкранного режима, сглаживания, оверлеев и всех игровых сцен.

Тест создаёт отдельный 32-разрядный процесс в новой папке внутри `build`. Имя тестового файла WALL-E.exe требуется для выбора ветви рендерера, используемой игрой. Этот файл должен оставаться в папке теста. Тест проверяет цвет пикселей до и после смены разрешения, оба режима, отсутствие и повреждение DXVK. Для успешной проверки Vulkan нужен совместимый 32-разрядный драйвер. На RTX 4070 SUPER эти проверки прошли. Сравнение в самой игре приведено ниже.

## Архив замеров 0.24.0 · Steam · 13 декабря 2026

На RTX 4070 SUPER в двух коротких сценах Vulkan через DXVK давал больше кадров в секунду. Положение камеры, частицы и фаза анимации между запусками немного менялись. На других картах, при движении и в длительной игре результат может отличаться.

| Сцена | DirectX 9, FPS | Vulkan, FPS | P99 DX9, мс | P99 Vulkan, мс |
| --- | ---: | ---: | ---: | ---: |
| Жизнь на «Аксиоме» · TU_AXIOM | 64,9 | 109,9 | 17,08 | 9,97 |
| Скрытое сокровище · CO_PLAHI | 65,0 | 99,6 | 16,85 | 11,35 |
| CO_PLAHI · повтор в обратном порядке | 64,8 | 98,8 | 16,74 | 11,62 |

Условия — 2560 × 1440, MSAA ×8, полный профиль, текстуры ×4 с генерацией во время игры. В двух режимах видны тень под героем, отражения пола на «Аксиоме» и солнечная засветка на Земле. Журналы подтвердили активацию карт теней, GTAO, SSGI и SSR. В повторном тесте на Земле проверка теней продолжалась и после 390-го кадра, поскольку при высокой частоте кадров ранние записи могли приходиться на стартовую подсказку.

В измерительной сборке на основе e5a53f9 счётчик QueryPerformanceCounter отмечал каждый успешный возврат Present. Замеры включают полные интервалы с 10-й по 19-ю секунду на «Аксиоме» и с 14-й по 23-ю на Земле от первой подачи кадра. Средний FPS равен количеству интервалов, делённому на их сумму в секундах. P99 — верхняя граница для 99% интервалов. Снимки окна делались вне этих отрезков. Тест не измеряет частоту обновления монитора или задержку управления.

При старте максимальный интервал между кадрами достигал 1,80–2,43 с в Vulkan и 0,65–0,66 с в DirectX 9. Это отдельные паузы, по ним нельзя оценить полное время загрузки. На стартовой подсказке CO_PLAHI частота в Vulkan превышала 400 FPS. Оба эффекта исключены из игровых замеров и требуют отдельной проверки.

## Stress tests in 0.25.0

Close the game, open the developer panel, select 720p to 2160p and click **Тест Vulkan**. The standalone Rust executable uses wgpu with the Vulkan backend and generates its own geometry. Each run saves a local HTML report, PNG files and a CSV under the VulkanLab folder next to settings.ini. No Rust install is required to run the packaged test. The commands above build and run both modes from source. Use a fresh output directory each time.

The table above shows mean frame time in milliseconds with all objects and with visibility culling, in that order. The camera and sun use separate visibility tests. On one RTX 4070 SUPER, each test discarded 24 warmup frames and timed 240 offscreen frames including a GPU wait per frame. GPU timestamps are optional. All eight final PNG pairs matched byte for byte. The 96-light test showed no speedup. In the combined 4K test, P99 fell from 40.87 to 29.18 ms. These results measure the standalone renderer only.

The game still runs through Direct3D 9 or DXVK. Start a chapter from the developer panel to record intervals between successful Present calls in `Remastered/render.log`. After six seconds, each `DevStats` line covers about five seconds or 4096 frames. Look for average FPS, 99th percentile frame time and frames above 1000/30 ms. Menus and restarts count, so compare matching gameplay segments.

## Changes in 0.24.1

The new launcher control applies to both graphics backends. Choose 30, 60, 75, 90, 120, 144, 165 or 240 FPS, or select “Без лимита” to remove the cap. The default is 120 FPS. The setting persists across presets and takes effect at the next launch.

The renderer downsamples material maps from the CPU copy and uploads each mip level once. The test in `tests/MaterialMips.cpp` verified byte-for-byte agreement with D3DX_FILTER_BOX across 63 levels, including alpha. Compile it from the repository root in an x86 Visual Studio Native Tools prompt using the command at the top of the file.

On one RTX 4070 SUPER at 2560 × 1440, MSAA ×8, full preset and runtime ×4 textures, the longest gap between successful Present calls during startup on TU_AXIOM fell from 2.36 s to 0.93 s uncapped. With a 120 FPS cap it measured 0.87 s on TU_AXIOM and 0.84 s on CO_PLAHI. These are individual gaps during startup. Total loading time also depends on how quickly the game advances its opening frames. The CO_PLAHI prompt ran at about 119 FPS with the cap enabled.

## Build and test

Use Windows x64, stable Rust x64 MSVC with Cargo, Visual Studio C++ Build Tools for x86 and x64, the Windows SDK, .NET Framework with WPF and the Windows tar utility. Run the PowerShell commands above at the project root. The preview installer is `build\WALL-E-Vulkan-Preview-Setup.exe`. The stable downloads in the README do not include the switch.

The build script fetches the official DXVK archive and verifies both the archive and the x32 D3D9 library against pinned SHA-256 hashes. The launcher includes the compressed runtime. A separate x86 process tests device creation and presentation before the game starts. Failure or a 20-second timeout selects system D3D9 for that session. Check the latest `Backend=` and `Device created` entries in `Remastered\render.log`. Select DirectX 9 manually if a later game-specific failure occurs.

The smoke test uses a hidden window in a unique build subdirectory. Keep the synthetic WALL-E.exe there. It exercises both backends, pixel readback across a resolution change and fallback with a missing or corrupt library. The Vulkan test requires a compatible 32-bit driver. These tests passed on an RTX 4070 SUPER. The separate in-game results are summarized below.

## 0.24.0 archive · Steam gameplay check · 13 December 2026

| Scene | DirectX 9 FPS | Vulkan FPS | DX9 P99 ms | Vulkan P99 ms |
| --- | ---: | ---: | ---: | ---: |
| TU_AXIOM | 64.9 | 109.9 | 17.08 | 9.97 |
| CO_PLAHI | 65.0 | 99.6 | 16.85 | 11.35 |
| CO_PLAHI with launch order reversed | 64.8 | 98.8 | 16.74 | 11.62 |

The instrumented build based on e5a53f9 ran at 2560 × 1440, MSAA ×8, full preset and runtime ×4 textures on one RTX 4070 SUPER. QueryPerformanceCounter measured intervals between successful Present returns. The samples include complete intervals from 10 to 19 seconds on TU_AXIOM and 14 to 23 seconds on CO_PLAHI after the first presentation. FPS is the reciprocal of the mean interval in seconds. P99 is the 99th percentile of frame times. Window captures were taken outside these intervals. These short stationary samples do not measure display refresh, input latency or long-session stability.

Both modes showed floor reflections on the Axiom and sun glare on Earth. Shadow maps, GTAO, SSGI and SSR were active in the logs. Camera and animation timing differed slightly. Startup included individual gaps of 1.80–2.43 s with DXVK and 0.65–0.66 s with Direct3D 9. These gaps do not measure total loading time. Vulkan exceeded 400 FPS on the opening prompt of CO_PLAHI. Both startup and prompt timings are excluded from the table.
