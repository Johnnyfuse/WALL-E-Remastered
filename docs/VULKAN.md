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

Тест создаёт отдельный 32-разрядный процесс в новой папке внутри `build`. Имя тестового файла WALL-E.exe требуется для выбора ветви рендерера, используемой игрой. Этот файл должен оставаться в папке теста. Тест проверяет цвет пикселей до и после смены разрешения, оба режима, отсутствие и повреждение DXVK. Для успешной проверки Vulkan нужен совместимый 32-разрядный драйвер. На RTX 4070 SUPER эти проверки прошли. Игровые уровни и частота кадров пока не проверены.

## Build and test

Use Windows x64, Visual Studio C++ Build Tools for x86 and x64, the Windows SDK, .NET Framework with WPF and the Windows tar utility. Run the PowerShell commands above at the project root. The preview installer is `build\WALL-E-Vulkan-Preview-Setup.exe`. The stable downloads in the README do not include the switch.

The build script fetches the official DXVK archive and verifies both the archive and the x32 D3D9 library against pinned SHA-256 hashes. The launcher includes the compressed runtime. A separate x86 process tests device creation and presentation before the game starts. Failure or a 20-second timeout selects system D3D9 for that session. Check the latest `Backend=` and `Device created` entries in `Remastered\render.log`. Select DirectX 9 manually if a later game-specific failure occurs.

The smoke test uses a hidden window in a unique build subdirectory. Keep the synthetic WALL-E.exe there. It exercises both backends, pixel readback across a resolution change and fallback with a missing or corrupt library. The Vulkan test requires a compatible 32-bit driver. These tests passed on an RTX 4070 SUPER. In-game levels, fullscreen behavior, overlays and frame rates remain unverified.
