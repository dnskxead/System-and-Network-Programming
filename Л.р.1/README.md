# Лабораторна робота №1 — Memory-Mapped Files та синхронізація процесів (WinAPI)

Чотири програми працюють з одним файлом `data.dat` (20–30 чисел `int` у діапазоні 10..100), відображеним у пам'ять,
і синхронізуються іменованим mutex `Global\MMF_MUTEX`.

| Програма | Файл | Опис |
|----------|------|------|
| №3 | `src/prog3_generator.c` | консоль: створює/перезаповнює `data.dat` |
| №1 | `src/prog1_sorter.c` | консоль: Hello Windows → пробіл → бульбашка ↑, пауза 1 с між ітераціями |
| №2 | `src/prog2_viewer.c` | вікно: таймер 0,5 с, числа як рядки з `*` |
| №4 | `src/prog4_quicksort.c` | консоль (додаткове): QuickSort ↓ паралельно з №1 |

Збірка (MinGW-w64): `cd src && make` → `bin/*.exe`.
Запуск: `prog3_generator.exe`, потім `prog2_viewer.exe`, `prog1_sorter.exe` (пробіл), `prog4_quicksort.exe`.
Ключі: `--delay N`, `--auto`, `--nosync`, `--net`, `--count N`, `--crash N`, шлях до файлу (у т.ч. UNC `\\PC1\Shared\data.dat`).

Звіт: `ГрицайДенис_СМП_ЛР_1.pdf` / `.docx`. Скриншоти — `screenshots/`, журнали запусків — `report/logs/`.
Програми перевірено під Wine 10 (Linux); запуск між реальними комп'ютерами Windows у мережі не перевірявся.
