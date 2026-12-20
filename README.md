# Доступ

Удалённый рабочий стол для Windows через [Tailscale](https://tailscale.com): открываете свой компьютер с телефона,
планшета или другого ПК прямо в браузере — без сторонних серверов, трафик идёт по вашей личной сети Tailscale.

## Установка

1. Установите Tailscale на компьютер и на устройство, с которого будете подключаться, войдите в одну учётную запись.
2. В админке Tailscale ([DNS](https://login.tailscale.com/admin/dns)) включите **MagicDNS** и **HTTPS Certificates**.
3. Скачайте `Dostup-<версия>-windows-x64-setup.exe` со страницы
   [релизов](https://github.com/podschetsimkart-cmyk/dostup/releases/latest) и запустите.
   Установщик без цифровой подписи: если Windows SmartScreen предупредит — «Подробнее» → «Выполнить в любом случае».

## Подключение

После запуска «Доступ» появится в трее. В окне программы — QR-код и ссылка вида
`https://<имя-компьютера>.<tailnet>.ts.net:7443`. Отсканируйте QR телефоном или откройте ссылку в браузере на любом
устройстве из вашей сети Tailscale. Другие компьютеры с «Доступом» видны в разделе «Мои устройства».

Подключаться к другим компьютерам можно прямо из программы: «Подключиться к компьютеру…» в панели или в меню трея
открывает список ваших компьютеров из Tailscale, а удалённый стол — в отдельном окне (нужен Microsoft Edge WebView2,
он уже есть в Windows 10/11). F11 или двойной щелчок по заголовку — во весь экран.

Есть и «Прямая сеть» — подключение по локальной сети или другому VPN по ссылке с кодом доступа.

## Сборка

Только через GitHub Actions (`.github/workflows/build-windows.yml`): Visual Studio 2022, CMake, Python 3.
Локально: `windows/build.ps1`, затем `windows/release.ps1`.

Новости и обновления — Telegram-канал [@stich_lab](https://t.me/stich_lab).

## Лицензия

AGPL-3.0 (см. [LICENSE](LICENSE), сторонние компоненты — [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md)).
Основано на [TailRemote](https://github.com/LewisOrton/tailremote).
