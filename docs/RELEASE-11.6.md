## Update Reliability · Windows x64 · OpenGL / Vulkan

Open Settings → EroClient and return to a folder list to check for updates. The helper retries temporary check failures twice and respects GitHub rate limits. The client distinguishes network failures, missing EroUpdater.exe, signature errors and an up-to-date installation.

Keep EroUpdater.exe beside EroClient.exe. Diagnostics are stored locally in `%LOCALAPPDATA%\EroClient\updater.log`. Older versions still use their original checker. If automatic detection fails, extract the signed Windows ZIP to a new folder. Native Windows testing of the full update cycle is pending.

## Проверка обновлений

Откройте настройки EroClient и перейдите к списку папок. Кнопка «Проверить обновления» запускает проверку вручную. При временной ошибке помощник повторит запрос дважды. При ограничении GitHub клиент покажет время ожидания. Отдельные сообщения объясняют ошибку сети, отсутствие EroUpdater.exe и проблему с подписью.

Храните EroUpdater.exe рядом с EroClient.exe. Локальный журнал находится в `%LOCALAPPDATA%\EroClient\updater.log`. Старые версии используют прежний механизм проверки. Если обновление не обнаружено, распакуйте подписанный Windows ZIP в новую папку. Полный цикл обновления на Windows ещё предстоит проверить.
