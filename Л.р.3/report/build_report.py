# -*- coding: utf-8 -*-
"""Складає звіт ГрицайДенис_СМП_ЛР_3.docx на основі шаблону ЛР (рамка + штамп)."""
import os, shutil, subprocess, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docxlib import Doc
from winapi_ref import API

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, 'DiskInfo')
TPL = '/home/denys/Навчання/3курс/1семестр/ЛМІ/ГрицайДенис_ЛР_7.docx'
OUT = os.path.join(ROOT, 'ГрицайДенис_СМП_ЛР_3.docx')
BUILD = '/tmp/claude-1000/report_build3'
REPO = 'https://github.com/dnskxead/System-and-Network-Programming'
SH = os.path.join(ROOT, 'screenshots')


def read(p):
    return open(p, encoding='utf8').read()


def logtxt(name):
    return read(os.path.join(HERE, 'logs', name)).rstrip('\n')


def section(name, start_marker, end_marker=None, maxlines=60):
    """Фрагмент report.txt: від рядка з start_marker до наступного заголовка розділу."""
    lines = logtxt(name).splitlines()
    i = next(k for k, l in enumerate(lines) if start_marker in l) - 1
    j = len(lines)
    for k in range(i + 3, len(lines)):
        if lines[k].startswith('=====') and k + 2 < len(lines) and lines[k + 2].startswith('====='):
            j = k
            break
    return '\n'.join(lines[i:j][:maxlines]).rstrip()


d = Doc()
d.title('Лабораторна робота 3')
d.title('Тема № 3. Створення утиліти «DiskInfo»')
d.para('Мета: ознайомитися з можливостями WinAPI щодо отримання інформації про дискову підсистему, файлові системи, системну пам’ять, користувацьке середовище та каталоги системи; '
       'навчитися створювати системні утиліти моніторингу та інструменти спостереження за змінами у файловій системі. Утиліта DiskInfo виводить системну інформацію подібно до wmic, '
       'Get-PSDrive, df, lsblk, top, але лише засобами WinAPI, без сторонніх бібліотек.')
d.h1('Хід роботи')

# ------------------------------------------------------------ 0
d.h1('Завдання 0. Середовище, склад проєкту та репозиторій')
d.para('Утиліта написана мовою C++ (стандарт C++11) з прямими викликами WinAPI (без MFC, Qt, Boost та інших бібліотек); використано лише заголовки Windows SDK/MinGW і стандартну бібліотеку для рядків і контейнерів. '
       'Збирання: MinGW-w64 (x86_64-w64-mingw32-g++, ключі -O2 -Wall -Wextra -static), Makefile лежить у каталозі DiskInfo. Запуск і перевірка виконані під Wine 10 (Linux) у віртуальному дисплеї: '
       'усі журнали та скриншоти отримані саме так, тому значення дисків (C:, Z:), користувача й пам’яті відповідають тестовому середовищу, а SMART недоступний (немає справжніх фізичних дисків і прав адміністратора Windows). '
       'Код написаний для Windows 7 і новіших; на справжньому Windows утиліта повертає відомості про реальні диски.')
d.para('Структура проєкту відповідає рекомендованій у завданні (main, DiskInfo, MemoryInfo, UserInfo, Watcher, utils) з додатковими модулями для додаткових завдань:')
d.code('Л.р.3/\n'
       '├── DiskInfo/\n'
       '│   ├── main.cpp                 - точка входу, розбір аргументів, меню режимів\n'
       '│   ├── DiskInfo.cpp/.h          - п.1-4, дод. C (SSD/HDD), дод. D (томи)\n'
       '│   ├── MemoryInfo.cpp/.h        - п.5: GlobalMemoryStatus(Ex)\n'
       '│   ├── UserInfo.cpp/.h          - п.6-7: ім’я ПК, користувач, SID, групи, UAC\n'
       '│   ├── SysInfo.cpp/.h           - п.8: системні каталоги; дод. E: процесор і версія ОС\n'
       '│   ├── Watcher.cpp/.h           - п.9: сповіщення про зміни каталогу + log\n'
       '│   ├── DiskBench.cpp/.h         - дод. A: швидкість читання/запису\n'
       '│   ├── DiskSmart.cpp/.h         - дод. B: SMART (DeviceIoControl)\n'
       '│   ├── utils.cpp/.h             - вивід UTF-8, форматування, обробка Ctrl+C\n'
       '│   └── Makefile\n'
       '├── bin/DiskInfo.exe\n'
       '├── test/run_tests.sh            - тестовий стенд (Wine)\n'
       '├── report/, screenshots/        - генератор звіту, журнали, знімки екрана', size=17)
d.para('Репозиторій (гілка lab3): ' + REPO + '/tree/lab3')

# ------------------------------------------------------------ 1 theory
d.h1('Завдання 1. Теоретичні відомості')
d.h2('1.1. Дискова підсистема та файлові системи')
d.para('Для програми диск - це **логічний диск** (том), якому відповідає літера (C:, D:…) або точка монтування. Том розташований на одному чи кількох розділах фізичного пристрою (HDD, SSD, USB-накопичувач). '
       'GetLogicalDrives/GetLogicalDriveStrings повідомляють, які літери існують; GetDriveType - який це тип носія; GetVolumeInformation - що на ньому за файлова система; GetDiskFreeSpaceEx - скільки місця.')
d.table(['ФС', 'Особливості'], [
    ['NTFS', 'основна ФС Windows: ACL, журнал, EFS-шифрування, стиснення, квоти, жорсткі та символічні посилання, іменовані потоки, імена до 255 символів Unicode'],
    ['FAT32', 'проста сумісна ФС для флешок і SD-карт: файл до 4 ГБ, без ACL і журналу'],
    ['exFAT', 'розширення FAT для флеш-накопичувачів: файли понад 4 ГБ, без журналу та ACL'],
    ['ReFS', 'стійка до збоїв ФС для серверів і сховищ: контрольні суми, спільні блоки, без стиснення/EFS на старих версіях'],
    ['CDFS / UDF', 'файлові системи оптичних дисків; UDF - також для флешок і Blu-ray'],
], [1800, 7566], size=22)
d.h2('1.2. Пам’ять')
d.para('Windows подає **фізичну пам’ять** (RAM), **файл підкачки** (pagefile; сума RAM і pagefile - «commit limit») та **віртуальний адресний простір** процесу (128 ТБ у x64 для користувацького режиму, 2-4 ГБ у 32-бітному). '
       'GlobalMemoryStatus повертає відомості у структурі з 32-бітними полями, GlobalMemoryStatusEx - з 64-бітними (коректно для RAM понад 4 ГБ).')
d.h2('1.3. Комп’ютер, користувач, безпека')
d.para('Ім’я комп’ютера існує у кількох форматах: NetBIOS (до 15 символів), DNS-ім’я хоста, домен, повне (FQDN) та «фізичні» варіанти для кластерів. Користувача ідентифікує **SID** (Security Identifier, напр. S-1-5-21-…-1000); '
       'його маркер доступу (access token) містить групи безпеки та ознаку підвищення (UAC): стандартний процес адміністратора працює з обмеженим токеном, доки не буде підвищено права.')
d.h2('1.4. Сповіщення про зміни файлової системи')
d.para('Опитування каталогу циклом неефективне. Windows пропонує сповіщення: FindFirstChangeNotification створює об’єкт ядра, що «спрацьовує» при зміні каталогу згідно з фільтром; '
       'ReadDirectoryChangesW додатково повертає імена змінених файлів і дію (створено, видалено, змінено, перейменовано). Це основа антивірусів, синхронізаторів (OneDrive, Dropbox), IDE та систем збирання.')
d.h2('1.5. SMART, SSD і HDD')
d.para('SMART (Self-Monitoring, Analysis and Reporting Technology) - вбудований у диск механізм самодіагностики: набір атрибутів (температура, години роботи, переназначені сектори, знос SSD) із поточними, найгіршими й пороговими значеннями. '
       'Якщо значення атрибута опускається до порога - диск «деградує». Читається ATA-командою SMART READ DATA через IOCTL_ATA_PASS_THROUGH. SSD відрізняється від HDD відсутністю штрафу на позиціонування (IncursSeekPenalty = FALSE).')

# ------------------------------------------------------------ 2
d.h1('Завдання 2. Опис програми та її призначення')
d.para('DiskInfo - консольна утиліта, що без аргументів виводить повний звіт про систему, а за ключами виконує окремі завдання: спостереження за каталогом, тест швидкості, SMART. Усі виклики - прямі функції WinAPI (Unicode-версії), '
       'виведення кирилиці - через WriteConsoleW, тому коректно відображається в будь-якій кодовій сторінці консолі.')
d.table(['Команда', 'Що виконує', 'Пункт завдання'], [
    ['DiskInfo', 'повний звіт: розділи 1-8, C, D, E', '1-8, C, D, E'],
    ['DiskInfo --drives', 'логічні диски, їх тип і пояснення', '1, 2'],
    ['DiskInfo --fs', 'мітка, серійний номер, довжина імені, ФС, прапори', '3'],
    ['DiskInfo --space', 'розмір, вільно, доступно, %', '4'],
    ['DiskInfo --memory', 'GlobalMemoryStatus і GlobalMemoryStatusEx', '5'],
    ['DiskInfo --user', 'ім’я ПК (усі типи), користувач, SID, групи, UAC', '6, 7'],
    ['DiskInfo --dirs', 'системні каталоги', '8'],
    ['DiskInfo --watch каталог [--seconds N] [--log файл] [--rdcw]', 'спостереження за змінами + log-файл (час, тип, ім’я)', '9'],
    ['DiskInfo --bench [каталог] [--size МБ]', 'швидкість читання/запису', 'A'],
    ['DiskInfo --smart', 'SMART фізичних дисків', 'B'],
    ['DiskInfo --media / --volumes / --cpu', 'SSD/HDD; томи та точки монтування; процесор і ОС', 'C, D, E'],
    ['DiskInfo --all', 'повний звіт + тест швидкості + SMART', 'усе'],
], [3500, 4400, 1466], size=20)

# ------------------------------------------------------------ 3
d.h1('Завдання 3. Глобальні змінні, константи та структури')
d.table(['Ім’я', 'Тип', 'Файл', 'Призначення'], [
    ['g_lStop', 'volatile LONG', 'utils.cpp', 'Прапорець зупинки; піднімається CtrlHandler при Ctrl+C / закритті консолі. Цикли спостереження й очікування перевіряють його і коректно завершуються (закриваються дескриптори, дописується log).'],
    ['g_aFsFlags[]', 'static const FSFLAG[]', 'DiskInfo.cpp', 'Таблиця прапорів файлової системи: маска, ім’я константи, пояснення; перебирається при виведенні розділу 3.'],
    ['g_aFilters[] / N_FILTERS', 'static const FILTER[] / int', 'Watcher.cpp', 'П’ять прапорів FILE_NOTIFY_CHANGE_* (FILE_NAME, DIR_NAME, LAST_WRITE, ATTRIBUTES, SIZE) з поясненнями: на кожен створюється своє сповіщення.'],
    ['g_fLog', 'static FILE*', 'Watcher.cpp', 'Відкритий log-файл спостереження (запис «час | тип події | ім’я файлу»).'],
], [1900, 1900, 1500, 4066], size=20)
d.table(['Структура / константа', 'Призначення'], [
    ['FSFLAG {dwMask, szName, szMeaning}', 'опис одного прапора ФС'],
    ['FILTER {dwFlag, szName, szMeaning}', 'опис фільтра сповіщень'],
    ['ENTRY {ullSize, ftWrite, dwAttr}; SNAPSHOT = map<wstring, ENTRY>', 'знімок каталогу: розмір, час запису, атрибути кожного файлу (для визначення імені файлу й типу зміни)'],
    ['SEEKQUERY / SEEKDESC', 'запит і відповідь IOCTL_STORAGE_QUERY_PROPERTY для StorageDeviceSeekPenaltyProperty (SSD/HDD)'],
    ['ATA_BUF {ATA_PASS_THROUGH_EX, abData[512]}', 'буфер команди ATA SMART (IOCTL_ATA_PASS_THROUGH)'],
    ['SMART_CMD = 0xB0, SMART_READ_DATA = 0xD0, SMART_READ_THR = 0xD1', 'код ATA-команди SMART і її підкоманди (значення та порогові значення атрибутів)'],
], [4300, 5066], size=20)
d.para('Іменування за угорською нотацією: префікси a (масив), n (ціле), dw (DWORD), ull (unsigned long long), h (дескриптор), lp (вказівник), sz (рядок з нулем), wsz (рядок wchar_t з нулем), ab (масив байтів), i (індекс), l (LONG), cb/cch (лічильник байтів/символів), b (прапорець); '
       'глобальні змінні починаються з g_.')

# ------------------------------------------------------------ 4
d.h1('Завдання 4. Методи та прийоми')
d.bullet('**Unicode-версії API.** Усі функції викликаються у W-варіанті (GetVolumeInformationW, CreateFileW…), тому мітки томів та імена файлів із кирилицею обробляються правильно; внутрішнє подання рядків - UTF-8, перетворення - WideCharToMultiByte/MultiByteToWideChar.')
d.bullet('**Безпечне опитування дисків.** SetErrorMode(SEM_FAILCRITICALERRORS) забороняє системні діалоги «Вставте диск» для порожніх приводів; помилка ERROR_NOT_READY інтерпретується як «диск не готовий».')
d.bullet('**Таблиці даних замість гілок if.** Прапори ФС і фільтри сповіщень описані масивами структур, тому виведення - один цикл по таблиці.')
d.bullet('**Подвійний підхід до моніторингу.** Режим 1 - п’ять об’єктів FindFirstChangeNotification: WaitForMultipleObjects чекає будь-який, WaitForSingleObject(h, 0) визначає, які прапори спрацювали, FindNextChangeNotification перевзводить сповіщення; ім’я файлу й точний вид зміни отримуються порівнянням знімків каталогу. '
         'Режим 2 (--rdcw) - ReadDirectoryChangesW з OVERLAPPED: імена та дії надаються системою.')
d.bullet('**Реакція на Ctrl+C.** Очікування розбито на відрізки по 250 мс із перевіркою g_lStop, щоб завершувати спостереження без аварії та з закриттям дескрипторів і log.')
d.bullet('**Тип носія SSD/HDD.** Том відкривається як \\\\.\\C: з dwDesiredAccess = 0 (потрібно лише для запиту), DeviceIoControl(IOCTL_STORAGE_QUERY_PROPERTY, StorageDeviceSeekPenaltyProperty).')
d.bullet('**SMART.** ATA-команда B0h через IOCTL_ATA_PASS_THROUGH: у командних регістрах (task file) сигнатура 4Fh/C2h, feature D0h (значення) та D1h (пороги); буфер 512 байт містить 30 записів по 12 байт (ID, прапори, значення, найгірше, RAW); стан «OK/попередження» визначається порівнянням значення з порогом.')
d.bullet('**Тест швидкості.** Запис блоками по 1 МБ з FILE_FLAG_WRITE_THROUGH + FlushFileBuffers, читання з FILE_FLAG_NO_BUFFERING (вирівняний буфер VirtualAlloc); час - GetTickCount64 та QueryPerformanceCounter, швидкість = МБ / с.')
d.bullet('**Справжня версія ОС.** GetVersionEx без маніфесту повертає застарілу версію, тому додатково викликається RtlGetVersion з ntdll.dll через GetProcAddress.')
d.bullet('**Обробка помилок.** Кожен виклик перевіряється; помилка виводиться разом із кодом і текстом системи (FormatMessageW); недоступні відомості не зупиняють звіт.')

# ------------------------------------------------------------ 5 structure
d.h1('Завдання 5. Структура програми')
d.table(['Функція', 'Файл', 'Призначення'], [
    ['main', 'main.cpp', 'розбір аргументів, вибір режиму, встановлення CtrlHandler і SEM_FAILCRITICALERRORS'],
    ['FullReport, Usage', 'main.cpp', 'повний звіт; довідка'],
    ['WideToUtf8, Utf8ToWide, Out, Title, Group, FormatGb/Mb/Size, NowStamp, ErrorText, CtrlHandler', 'utils.cpp', 'допоміжні: рядки, форматування, вивід через WriteConsoleW, час, помилки, Ctrl+C'],
    ['GetRoots (static)', 'DiskInfo.cpp', 'перелік коренів дисків (GetLogicalDriveStrings)'],
    ['ShowLogicalDrives, ShowDriveTypes, ShowVolumeInfo, ShowDiskSpace', 'DiskInfo.cpp', 'розділи 1-4'],
    ['ShowMediaKind, ShowVolumes', 'DiskInfo.cpp', 'додаткові C, D'],
    ['ShowMemoryInfo', 'MemoryInfo.cpp', 'розділ 5'],
    ['ShowComputerName, ShowUserInfo, AccountOfSid', 'UserInfo.cpp', 'розділи 6-7'],
    ['ShowSystemDirs, ShowCpuAndOs, ArchName', 'SysInfo.cpp', 'розділ 8; додаткове E'],
    ['WatchDirectory, WatchWithNotifications, WatchWithRdcw, TakeSnapshot, DiffSnapshots, LogEvent', 'Watcher.cpp', 'розділ 9: моніторинг, знімки, запис log'],
    ['RunDiskBenchmark', 'DiskBench.cpp', 'додаткове A'],
    ['ShowSmartInfo, AtaSmart, AttrName, BusName', 'DiskSmart.cpp', 'додаткове B'],
], [4200, 1700, 3466], size=20)

# ------------------------------------------------------------ 6 api
d.h1('Завдання 6. Опис використаних функцій WinAPI', pagebreak=True)
d.para('Розбір виконано за шаблоном: тип значення, що повертається; його зміст; параметри; дія функції; особливості; для параметрів-констант - споріднені константи.')
for i, a in enumerate(API, 1):
    d.h2(f'6.{i}. {a["name"]}')
    d.label('Синтаксис')
    d.code(a['syntax'], size=17)
    d.para(f'**Тип значення, що повертається:** {a["ret"]}')
    d.para(f'**Що воно означає:** {a["meaning"]}')
    if a['params']:
        d.para('**Параметри:**')
        for n, t, m in a['params']:
            d.bullet(f'`{n}` ({t}) - {m}')
    d.para(f'**Що виконує функція:** {a["does"]}')
    if a['notes']:
        d.para(f'**Особливості:** {a["notes"]}')
    for grp, items in a['consts']:
        d.para(f'**Константи ({grp}):**')
        for c, t in items:
            d.bullet(f'`{c}` - {t}')

# ------------------------------------------------------------ 7 results
d.h1('Завдання 7. Результати роботи утиліти', pagebreak=True)
d.para('Нижче наведено фрагменти виведення (тестове середовище Wine; на реальному Windows з’являються відомості про реальні диски) та скриншоти.')
d.h2('7.1. Логічні диски, типи (п. 1-2)')
d.code(section('report.txt', '1. Логічні диски', maxlines=12), size=16)
d.code(section('report.txt', '2. Типи дисків', maxlines=9), size=16)
d.h2('7.2. Файлова система та прапори (п. 3)')
fs = logtxt('report.txt').splitlines()
i = next(k for k, l in enumerate(fs) if '--- Диск C:' in l)
d.code('\n'.join(fs[i:i + 12]), size=16)
d.para('Прапори виведено для кожного диска повним списком із позначкою [+]/[-] (підтримується / ні) та поясненням; у тестовому середовищі Wine встановлено лише частину прапорів, на NTFS справжнього Windows увімкнено, зокрема, '
       'FILE_UNICODE_ON_DISK, FILE_PERSISTENT_ACLS, FILE_FILE_COMPRESSION, FILE_SUPPORTS_ENCRYPTION, FILE_SUPPORTS_USN_JOURNAL, FILE_SUPPORTS_HARD_LINKS, FILE_SUPPORTS_REPARSE_POINTS.')
d.h2('7.3. Простір і пам’ять (п. 4-5)')
d.code(section('report.txt', '4. Вільний і зайнятий', maxlines=9), size=16)
d.code(section('report.txt', '5. Системна пам', maxlines=28), size=16)
d.h2('7.4. Комп’ютер, користувач, каталоги (п. 6-8)')
d.code(section('report.txt', '6. Ім', maxlines=14), size=16)
d.code(section('report.txt', '7. Поточний користувач', maxlines=22), size=16)
d.code(section('report.txt', '8. Системні каталоги', maxlines=8), size=16)
d.h2('7.5. Додаткові C, D, E')
d.code(section('report.txt', 'C. Тип носія', maxlines=9) + '\n' + section('report.txt', 'D. Томи', maxlines=14), size=15)
d.code(section('report.txt', 'E. Процесор', maxlines=22), size=15)
d.h2('7.6. Додаткові A (швидкість) та B (SMART)')
d.code(logtxt('bench.txt'), size=15)
d.para('Швидкість, виміряна у Wine, завищена (запис потрапляє в кеш хост-системи); на реальному диску значення відповідають швидкості носія: ~100-200 МБ/с для HDD, 400-550 МБ/с для SATA SSD, понад 1000 МБ/с для NVMe.')
d.code(logtxt('smart.txt'), size=15)
d.para('У тестовому середовищі SMART недоступний (віртуальний диск не підтримує ATA-команд), тому утиліта виводить причину й продовжує роботу. На фізичному диску від імені адміністратора виводиться таблиця атрибутів ID / значення / найгірше / поріг / RAW, температура та загальний стан.')

shots = [
    ('01_drives_types.png', 'Рис. 1. Розділи 1-2: логічні диски, статус, типи і пояснення.'),
    ('02_filesystem.png', 'Рис. 2. Розділ 3: мітка, серійний номер, довжина імені, файлова система, прапори.'),
    ('03_space_memory.png', 'Рис. 3. Розділи 4-5: вільний і зайнятий простір, пам’ять (GlobalMemoryStatus/Ex).'),
    ('04_computer_user_dirs.png', 'Рис. 4. Розділи 6-8: ім’я комп’ютера, користувач, SID, групи, UAC, системні каталоги.'),
    ('05_media_volumes_cpu.png', 'Рис. 5. Додаткові C, D, E: SSD/HDD, томи й точки монтування, процесор і версія ОС.'),
    ('06_bench_smart.png', 'Рис. 6. Додаткові A, B: тест швидкості та запит SMART.'),
]
for f, cap in shots:
    p = os.path.join(SH, f)
    if os.path.exists(p):
        d.image(p, 16.0, cap)

# ------------------------------------------------------------ 8 watcher
d.h1('Завдання 8. Відстеження змін у каталозі (п. 9)', pagebreak=True)
d.para('Спостерігається каталог із файлами, над якими виконуються дії: створення, дописування, створення каталогу, перейменування, створення великого файлу, зміна атрибутів (read-only), touch, видалення. '
       'Фіксуються більше трьох різних типів подій: створення/видалення файлу (FILE_NAME), створення/видалення каталогу (DIR_NAME), зміна розміру (SIZE), модифікація (LAST_WRITE), зміна атрибутів (ATTRIBUTES).')
d.label('Режим FindFirstChangeNotification + порівняння знімків: log-файл (час | тип події | ім’я файлу)')
d.code(logtxt('watch_notify.log'), size=16)
d.label('Режим ReadDirectoryChangesW: log-файл')
d.code(logtxt('watch_rdcw.log'), size=16)
d.table(['Дія над файлом', 'Спрацьовує прапор / подія', 'Як відображається'], [
    ['створення файлу, видалення', 'FILE_NOTIFY_CHANGE_FILE_NAME', 'ФАЙЛ СТВОРЕНО / ВИДАЛЕНО'],
    ['створення/видалення каталогу', 'FILE_NOTIFY_CHANGE_DIR_NAME', 'КАТАЛОГ СТВОРЕНО / ВИДАЛЕНО'],
    ['дописування в файл', 'FILE_NOTIFY_CHANGE_SIZE + LAST_WRITE', 'ЗМІНА РОЗМІРУ (6 → 16 байт), МОДИФІКАЦІЯ'],
    ['touch', 'FILE_NOTIFY_CHANGE_LAST_WRITE', 'МОДИФІКАЦІЯ'],
    ['read-only (chmod 444)', 'FILE_NOTIFY_CHANGE_ATTRIBUTES', 'ЗМІНА АТРИБУТІВ: A → RA'],
    ['перейменування', 'FILE_NAME (у режимі 1); RENAMED_OLD/NEW_NAME (у режимі 2)', 'режим 1: видалено + створено; режим 2: пара old/new'],
], [3200, 3600, 2566], size=20)
d.para('Висновок про відмінності режимів: FindFirstChangeNotification простіший і не втрачає факту зміни, але не називає файл (потрібне порівняння знімків; швидкі послідовні зміни об’єднуються в одне сповіщення); '
       'ReadDirectoryChangesW повертає точні імена й дії, зокрема розрізняє перейменування, проте потребує буфера і може втрачати записи при переповненні.')
for f, cap in [('07_watch_notifications.png', 'Рис. 7. Режим --watch: живий вивід подій і запис у log.')]:
    p = os.path.join(SH, f)
    if os.path.exists(p):
        d.image(p, 16.0, cap)
d.label('Обробка помилки: каталог не існує')
d.code(logtxt('watch_error.txt'), size=16)

d.h1('Висновки')
d.para('Створено утиліту DiskInfo на WinAPI, яка виводить: список логічних дисків, їх тип і доступність, мітку, серійний номер, файлову систему з прапорами можливостей, розмір/вільне/зайняте місце, системну пам’ять '
       '(GlobalMemoryStatus та GlobalMemoryStatusEx), імена комп’ютера в усіх форматах, користувача з SID, групами та UAC, системні каталоги; стежить за змінами каталогу двома способами з записом у log; '
       'також реалізовано всі додаткові завдання: тест швидкості, SMART, визначення SSD/HDD, томи й точки монтування, відомості про процесор і ОС. '
       'Практично підтверджено, що сповіщення FindFirstChangeNotification не містять імені файлу (потрібне порівняння знімків), тоді як ReadDirectoryChangesW повертає його разом із дією, а GetVersionEx без маніфесту повертає неточну версію ОС.')
d.para('Посилання на роботу - ' + REPO + '/tree/lab3')

# ------------------------------------------------------------ appendix
d.h1('Додаток А. Тексти програм', pagebreak=True)
files = ['main.cpp', 'utils.h', 'utils.cpp', 'DiskInfo.h', 'DiskInfo.cpp', 'MemoryInfo.h', 'MemoryInfo.cpp', 'UserInfo.h', 'UserInfo.cpp',
         'SysInfo.h', 'SysInfo.cpp', 'Watcher.h', 'Watcher.cpp', 'DiskBench.h', 'DiskBench.cpp', 'DiskSmart.h', 'DiskSmart.cpp', 'Makefile']
for n, fn in enumerate(files, 1):
    d.h2(f'А.{n}. {fn}')
    d.code(read(os.path.join(SRC, fn)).rstrip('\n'), size=15, per_row=55)

# ------------------------------------------------------------ assembly
if os.path.exists(BUILD):
    shutil.rmtree(BUILD)
with zipfile.ZipFile(TPL) as z:
    z.extractall(BUILD)
doc_xml = read(os.path.join(BUILD, 'word/document.xml'))
open(os.path.join(BUILD, 'word/document.xml'), 'w', encoding='utf8').write(d.render(doc_xml))
for f in ('footer2.xml', 'footer3.xml'):
    p = os.path.join(BUILD, 'word', f)
    s = read(p).replace('Піонтківський В. І.', 'Власенко О.').replace('Лр7', 'Лр3')
    open(p, 'w', encoding='utf8').write(s)
rels_p = os.path.join(BUILD, 'word/_rels/document.xml.rels')
rels = read(rels_p).replace('https://github.com/dnskxead/lmi-lr7-accessibility', REPO)
os.makedirs(os.path.join(BUILD, 'word/media'), exist_ok=True)
add = ''
for rid, name, path in d.images:
    shutil.copy(path, os.path.join(BUILD, 'word/media', name))
    add += f'<Relationship Id="{rid}" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/{name}"/>'
open(rels_p, 'w', encoding='utf8').write(rels.replace('</Relationships>', add + '</Relationships>'))
if os.path.exists(OUT):
    os.remove(OUT)
with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
    z.write(os.path.join(BUILD, '[Content_Types].xml'), '[Content_Types].xml')
    for base, _, fl in os.walk(BUILD):
        for f in fl:
            full = os.path.join(base, f)
            arc = os.path.relpath(full, BUILD)
            if arc != '[Content_Types].xml':
                z.write(full, arc)
subprocess.run(['soffice', '--headless', '--convert-to', 'pdf', '--outdir', ROOT, OUT], check=True,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
print('done')
