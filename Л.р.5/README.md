# Лабораторна робота №5 — DLL в C/C++ (Interface.dll, Compute.dll, MainApp.exe)

Збірка (MinGW-w64, POSIX-потоки): `make` → `bin/Interface.dll`, `bin/Compute.dll`, `bin/MainApp.exe`.

| Команда | Що виконує |
|---------|-----------|
| `MainApp --demo [потоків] [розмір]` | статичний Interface.dll; динамічне LoadLibraryW/GetProcAddress/FreeLibrary для Compute.dll |
| `MainApp --benchmark [файл.csv] [--quick]` | експерименти A–F: потоки, розмір, інтенсивність, пам'ять, затримки, синхронізація |
| `MainApp --timeline потоків розмір МБ файл.csv` | пам'ять, потоки, CPU в часі |
| `python3 report/plot_graphs.py` | графіки (matplotlib) |

Звіт: `ГрицайДенис_СМП_ЛР_5.pdf` / `.docx`; графіки — `report/graphs/`; дані — `report/logs/results.csv`.
Вимірювання виконано під Wine 10 (20 логічних процесорів).
