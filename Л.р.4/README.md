# Лабораторна робота №4 — Системний реєстр Windows (WinAPI, C++)

Збірка (MinGW-w64): `cd RegTool && make` → `bin/RegTool.exe`.

| Команда | Що виконує |
|---------|-----------|
| `RegTool --startup` | перелік автозавантаження (HKLM/HKCU Run, RunOnce, RunServices) |
| `RegTool --startup-add [ім'я] [шлях]` | додати запис у HKCU\...\Run (за замовчуванням MyAutoStartApp = WINWORD.EXE) |
| `RegTool --startup-verify / --startup-demo / --startup-remove` | перевірка, повний сценарій пп.4–6, видалення |
| `RegTool --tasks` | завдання планувальника з реєстру (TaskCache), SID через токен |
| `RegTool --export <ключ> <файл.reg>` / `--export-cmd` | експорт у .reg: власна генерація / reg.exe |
| `RegTool --import <файл.reg>` | reg import (напр., `reg/assoc_ttt.reg`) |
| `RegTool --demo / --demo-clean / --query / --search` | створення, зміна, видалення, перегляд, пошук |

Звіт: `ГрицайДенис_СМП_ЛР_4.pdf` / `.docx`; `.reg`-файли — `reg/`; скриншоти — `screenshots/`; журнали — `report/logs/`.
Перевірено під Wine 10 (власний реєстр Wine та RegEdit); завдання планувальника в тестовому реєстрі — синтетичні (`test/taskcache_fixture.reg`).
