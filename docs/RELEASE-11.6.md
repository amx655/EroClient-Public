# EroClient 11.6.0-alpha.11 — Motion & Seamless Update Refinement

## 🇷🇺 Что изменилось

**Ero Motion 2.1.** При смене раздела настроек, категории или вкладки браузера содержимое плавно проявляется. Панель сервера реагирует на смену адреса. Обновление списка не запускает анимацию каждой строки. Сохранены четыре режима и скорость 50–200%.

**Seamless Update 2.0.** Клиент проверяет статический манифест без GitHub REST API. Перед предложением обновления проверяется подпись RSA-3072, перед установкой — SHA-256 архива. Повторные запросы после ошибок выполняются с увеличивающимся интервалом. Доступ к GitHub Raw и Releases по-прежнему необходим.

## 🇬🇧 What's new

**Ero Motion 2.1.** Settings, categories, browser tabs and server details now fade on selection changes. List refreshes do not animate individual rows. All four modes and 50–200% speed remain available.

**Seamless Update 2.0.** The updater checks a static manifest without GitHub REST API calls, verifies the signed digest before offering a release and checks the downloaded ZIP before installation. Persistent caching, conditional requests and adaptive retries reduce repeated traffic. GitHub Raw and Releases must remain reachable.

### Windows x64 · Preview

OpenGL / Vulkan. Video recording disabled. Native Windows rendering, controls, restart persistence and FPS measurements pending. Перед тестированием сохраните копию настроек. Back up settings before testing.
