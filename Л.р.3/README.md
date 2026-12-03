# Лабораторна робота №3 — утиліта «DiskInfo» (WinAPI, C++)

Збірка (MinGW-w64): `cd DiskInfo && make` → `bin/DiskInfo.exe`.

| Команда | Що виконує |
|---------|-----------|
| `DiskInfo` | повний звіт: диски, типи, файлові системи, простір, пам'ять, ПК, користувач, каталоги, SSD/HDD, томи, процесор/ОС |
| `DiskInfo --watch <каталог> [--seconds N] [--log файл] [--rdcw]` | відстеження змін (FindFirstChangeNotification / ReadDirectoryChangesW) + log |
| `DiskInfo --bench [каталог] [--size МБ]` | швидкість читання/запису |
| `DiskInfo --smart` | SMART (потрібні права адміністратора) |
| `DiskInfo --drives / --fs / --space / --memory / --user / --dirs / --media / --volumes / --cpu` | окремі розділи |

Звіт: `ГрицайДенис_СМП_ЛР_3.pdf` / `.docx`; скриншоти — `screenshots/`, журнали — `report/logs/`.
Перевірено під Wine 10 (Linux); SMART у такому середовищі недоступний.
