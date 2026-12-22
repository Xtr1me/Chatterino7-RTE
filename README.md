# Chatterino7 RTE

Неофициальный форк [Chatterino7](https://github.com/SevenTV/chatterino7) для тех, кто читает чат Twitch в отдельном окне и хочет видеть оформление [ReYohoho (RTE)](https://ext.rte.net.ru/).

**[Скачать для Windows x64 — ZIP, 35 МБ](https://github.com/Xtr1me/Chatterino7-RTE/releases/download/v0.1.0/Chatterino7-RTE-0.1.0-Windows-x64.zip)** · [Все релизы](https://github.com/Xtr1me/Chatterino7-RTE/releases)

Распакуйте архив целиком и запустите `Chatterino7-RTE.exe` из папки `Chatterino7-RTE`. Установка не требуется. Кнопка **Code → Download ZIP** скачивает только исходники.

## Что добавлено

- Персональные значки, значки команды RTE и раскраски ников.
- Выбор приоритета между раскрасками RTE и 7TV. По умолчанию сначала используется RTE, затем 7TV, затем обычный цвет Twitch.
- Загрузка наборов эмоутов и картинок 7TV, BetterTTV и FrankerFaceZ через зеркало RTE. Если зеркало недоступно, клиент может повторить запрос напрямую.

## Как пользоваться

Откройте **Настройки → General → ReYohoho (RTE)** или введите `RTE` в поиске настроек. Все функции включены по умолчанию. После изменения настроек прокси перезапустите клиент.

У портативной сборки отдельный профиль. Войдите в Twitch через меню **anonymous** в самом форке, даже если вы уже вошли в обычный Chatterino. Если видите `OAuth token is missing`, после входа заново откройте канал.

Оформление выбирается в ReYohoho. Для загрузки раскраски клиент передаёт RTE публичный Twitch ID автора сообщения. Токен Twitch через зеркало RTE не передаётся.

## Разработка

Все доработки этого форка, сборка под Windows x64, проверка в живом чате и подготовка документации выполнены с помощью **OpenAI Codex**. Идея и пользовательское тестирование — [Xtr1me](https://github.com/Xtr1me).

В основе проекта — [Chatterino 2](https://github.com/Chatterino/chatterino2) и [Chatterino7](https://github.com/SevenTV/chatterino7). При интеграции использован [открытый код дополнения ReYohoho для FrankerFaceZ](https://github.com/reyohoho/FFZ-Add-Ons/tree/f4232952094185283b6d1d08f56724b7f00ac6b3/src/reyohoho-emotes-proxy).

[Сборка под Windows](BUILDING_ON_WINDOWS.md) · [Исходное описание Chatterino7](README.upstream.md) · [Лицензия](LICENSE)
