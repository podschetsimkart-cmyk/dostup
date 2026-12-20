# Доступ для Windows

Сборка: `windows/build.ps1` (нужны Visual Studio 2022, CMake 3.24+, Python 3), упаковка: `windows/release.ps1`.
Результат: `dist/Dostup-<версия>-windows-x64-setup.exe` и переносной `.zip`.

`-UnitTests` собирает модульные тесты (`ctest`), `-HttpTests` — `tailremote-http-test.exe` для
`tests/windows/test_http_contract.py`.

QR-код канала @stich_lab генерируется при сборке скриптом `scripts/gen_qr_header.py` в `StichLabQr.h`.
