# 0.24.0 · Vulkan Preview

## Сборка и проверка

Ветка использует существующий графический модуль Direct3D 9. Команды игры и эффекты мода передаются в системный Direct3D 9 или в [DXVK 3.2.1](https://github.com/doitsujin/dxvk/releases/tag/v3.2.1). Логика игры и игровые архивы остаются прежними.

Для сборки нужны Windows x64, Visual Studio Build Tools с MSVC для x86 и x64, Windows SDK, .NET Framework с WPF и системный tar.exe. Выполните в PowerShell из корня репозитория следующие команды.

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

## Проверка Steam · 13 декабря 2026

На RTX 4070 SUPER в двух коротких сценах Vulkan через DXVK давал больше кадров в секунду. Положение камеры, частицы и фаза анимации между запусками немного менялись. На других картах, при движении и в длительной игре результат может отличаться.

| Сцена | DirectX 9, FPS | Vulkan, FPS | P99 DX9, мс | P99 Vulkan, мс |
| --- | ---: | ---: | ---: | ---: |
| Жизнь на «Аксиоме» · TU_AXIOM | 64,9 | 109,9 | 17,08 | 9,97 |
| Скрытое сокровище · CO_PLAHI | 65,0 | 99,6 | 16,85 | 11,35 |
| CO_PLAHI · повтор в обратном порядке | 64,8 | 98,8 | 16,74 | 11,62 |

Условия — 2560 × 1440, MSAA ×8, полный профиль, текстуры ×4 с генерацией во время игры. В двух режимах видны тень под героем, отражения пола на «Аксиоме» и солнечная засветка на Земле. Журналы подтвердили активацию карт теней, GTAO, SSGI и SSR. В повторном тесте на Земле проверка теней продолжалась и после 390-го кадра, поскольку при высокой частоте кадров ранние записи могли приходиться на стартовую подсказку.

В измерительной сборке на основе e5a53f9 счётчик QueryPerformanceCounter отмечал каждый успешный возврат Present. Замеры включают полные интервалы с 10-й по 19-ю секунду на «Аксиоме» и с 14-й по 23-ю на Земле от первой подачи кадра. Средний FPS равен количеству интервалов, делённому на их сумму в секундах. P99 — верхняя граница для 99% интервалов. Снимки окна делались вне этих отрезков. Тест не измеряет частоту обновления монитора или задержку управления.

При старте максимальный интервал между кадрами достигал 1,80–2,43 с в Vulkan и 0,65–0,66 с в DirectX 9. Это отдельные паузы, по ним нельзя оценить полное время загрузки. На стартовой подсказке CO_PLAHI частота в Vulkan превышала 400 FPS. Оба эффекта исключены из игровых замеров и требуют отдельной проверки.

## Build and test

Use Windows x64, Visual Studio C++ Build Tools for x86 and x64, the Windows SDK, .NET Framework with WPF and the Windows tar utility. Run the PowerShell commands above at the project root. The preview installer is `build\WALL-E-Vulkan-Preview-Setup.exe`. The stable downloads in the README do not include the switch.

The build script fetches the official DXVK archive and verifies both the archive and the x32 D3D9 library against pinned SHA-256 hashes. The launcher includes the compressed runtime. A separate x86 process tests device creation and presentation before the game starts. Failure or a 20-second timeout selects system D3D9 for that session. Check the latest `Backend=` and `Device created` entries in `Remastered\render.log`. Select DirectX 9 manually if a later game-specific failure occurs.

The smoke test uses a hidden window in a unique build subdirectory. Keep the synthetic WALL-E.exe there. It exercises both backends, pixel readback across a resolution change and fallback with a missing or corrupt library. The Vulkan test requires a compatible 32-bit driver. These tests passed on an RTX 4070 SUPER. The separate in-game results are summarized below.

## Steam gameplay check · 13 December 2026

| Scene | DirectX 9 FPS | Vulkan FPS | DX9 P99 ms | Vulkan P99 ms |
| --- | ---: | ---: | ---: | ---: |
| TU_AXIOM | 64.9 | 109.9 | 17.08 | 9.97 |
| CO_PLAHI | 65.0 | 99.6 | 16.85 | 11.35 |
| CO_PLAHI with launch order reversed | 64.8 | 98.8 | 16.74 | 11.62 |

The instrumented build based on e5a53f9 ran at 2560 × 1440, MSAA ×8, full preset and runtime ×4 textures on one RTX 4070 SUPER. QueryPerformanceCounter measured intervals between successful Present returns. The samples include complete intervals from 10 to 19 seconds on TU_AXIOM and 14 to 23 seconds on CO_PLAHI after the first presentation. FPS is the reciprocal of the mean interval in seconds. P99 is the 99th percentile of frame times. Window captures were taken outside these intervals. These short stationary samples do not measure display refresh, input latency or long-session stability.

Both modes showed floor reflections on the Axiom and sun glare on Earth. Shadow maps, GTAO, SSGI and SSR were active in the logs. Camera and animation timing differed slightly. Startup included individual gaps of 1.80–2.43 s with DXVK and 0.65–0.66 s with Direct3D 9. These gaps do not measure total loading time. Vulkan exceeded 400 FPS on the opening prompt of CO_PLAHI. Both startup and prompt timings are excluded from the table.
