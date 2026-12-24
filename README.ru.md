<p align="center"><img src="data/ero_flow.png" width="90" alt="Ero Flow"></p>
<h1 align="center">EroClient</h1>
<p align="center">Windows x64 · OpenGL / Vulkan · 11.6.0-alpha.20</p>
<p align="center"><a href="README.md">English</a> · <a href="CHANGELOG.md">Изменения</a> · <a href="SECURITY.md">Безопасность</a> · <a href="THIRD_PARTY_NOTICES.md">Авторы</a></p>

EroClient — независимая модификация [TClient](https://github.com/TaterClient/TClient) и [DDNet](https://github.com/ddnet/ddnet) на основе [Teeworlds](https://github.com/teeworlds/teeworlds) для игроков [King of Gores](https://kog.tw/). Официального одобрения KoG нет. Перед включением дополнительных режимов ввода проверьте правила сервера.

## Возможности

- **Performance+** показывает время кадра и доступные сетевые замеры. После рывка откройте Diagnostics+ и посмотрите историю событий. Смещение предсказания не измеряет задержку ввода.
- **Session+** сравнивает попытки и время заморозки, если сервер передаёт нужные события. Quick Return предлагает переподключение. Восстановление позиции зависит от сервера.
- **Ero Chat+** позволяет назначить клавишу для работы с сообщениями. Перевод передаёт разрешённый текст настроенному внешнему сервису с вашего согласия.
- **Audio+ и Visual+** позволяют выбрать звуковые наборы, локальную музыку, тему и вид TAB. В Profiles+ можно перенести совместимые настройки другого клиента.

## Установка

Ориентир — Windows 10 или 11 x64 и драйвер с поддержкой OpenGL или Vulkan. Нативные проверки ещё не завершены. Минимальные требования к процессору и памяти не установлены.

1. Найдите подписанный ZIP для Windows в [Releases](https://github.com/amx655/EroClient-Public/releases). Если его нет, публичная сборка пока недоступна.
2. [Проверьте архив](SECURITY.md) и сохраните копии настроек, биндов и своих ресурсов. Полностью распакуйте ZIP в отдельную папку с правом записи.
3. Запустите `EroClient.exe`. Сохраните прежнюю установку. Даже в разных папках клиенты могут использовать общие данные пользователя.

Главное меню проверяет подписанные alpha, beta и финальные версии на GitHub. До предложения обновления проверяется подпись владельца, перед установкой загрузка сверяется с подписанным SHA-256. Интеграция со Steam не поставляется.

## Сборка и поддержка

Получите подмодули командой `git submodule update --init --recursive`. См. [сборку клиента](docs/BUILDING.md) и [сборку помощника](scripts/ero_updater/README.md). Цель клиента — `game-client`. При упаковке DDNet.exe получает имя EroClient.exe.

В [Issues](https://github.com/amx655/EroClient-Public/issues) укажите версию, Windows, графический API и шаги воспроизведения. Уберите имена игроков и секреты. Об уязвимостях сообщайте [приватно](SECURITY.md).

Благодарим Magnus Auvinen, Shereef Marzouk, Dennis Felsing, команды Teeworlds, DDRace, DDNet и TClient, переводчиков и авторов ресурсов. Сохранены [исходная лицензия](LICENSE) и [уведомления](THIRD_PARTY_NOTICES.md).
### Ero Presence

BestClient — inspiration for Ero Presence. EroClient uses its own implementation and visual identity.

Заимствована только концепция. Код и графика созданы самостоятельно. До [развёртывания сервиса](scripts/ero_presence/README.md) функция неактивна.
