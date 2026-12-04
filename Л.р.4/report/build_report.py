# -*- coding: utf-8 -*-
"""Складає звіт ГрицайДенис_СМП_ЛР_4.docx на основі шаблону ЛР (рамка + штамп)."""
import os, shutil, subprocess, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docxlib import Doc
from winapi_ref import API

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, 'RegTool')
REG = os.path.join(ROOT, 'reg')
SH = os.path.join(ROOT, 'screenshots')
TPL = '/home/denys/Навчання/3курс/1семестр/ЛМІ/ГрицайДенис_ЛР_7.docx'
OUT = os.path.join(ROOT, 'ГрицайДенис_СМП_ЛР_4.docx')
BUILD = '/tmp/claude-1000/report_build4'
REPO = 'https://github.com/dnskxead/System-and-Network-Programming'


def read(p):
    return open(p, encoding='utf8').read()


def logtxt(name, skip_header=True):
    lines = read(os.path.join(HERE, 'logs', name)).rstrip('\n').splitlines()
    out = []
    for l in lines:
        if l.startswith('====') or not l.strip() and not out:
            continue
        out.append(l)
    return '\n'.join(out)


def regfile(name):
    raw = open(os.path.join(REG, name), 'rb').read()
    if raw[:2] == b'\xff\xfe':
        return raw.decode('utf-16').lstrip('\ufeff').replace('\r\n', '\n').rstrip('\n')
    return raw.decode('utf-8').replace('\r\n', '\n').rstrip('\n')


def shot(d, f, cap, w=16.0):
    p = os.path.join(SH, f)
    if os.path.exists(p):
        d.image(p, w, cap)


d = Doc()
d.title('Лабораторна робота 4')
d.title('Тема № 4. Системний реєстр Windows')
d.para('Мета: ознайомитися зі структурою системного реєстру Windows, навчитися використовувати утиліту RegEdit, виконувати операції пошуку, читання, створення, редагування та експорту ключів; '
       'навчитися програмно працювати з реєстром через WinAPI та взаємодіяти з автозавантаженням і планувальником задач.')
d.h1('Хід роботи')

# ---------------------------------------------------------------- 0
d.h1('Завдання 0. Середовище, склад проєкту та репозиторій')
d.para('Програма RegTool написана мовою C++ (C++11) з прямими викликами WinAPI реєстру (RegOpenKeyEx, RegEnumValue, RegSetValueEx…), без сторонніх бібліотек; збирання - MinGW-w64 (x86_64-w64-mingw32-g++, -O2 -Wall -Wextra -static). '
       'Запуск і перевірка виконані під Wine 10 на Linux із власним реєстром Wine та його вбудованим RegEdit (скриншоти графічного RegEdit - саме з нього; інтерфейс україномовний). '
       'Wine не містить Планувальника задач Windows, тому для перевірки розділу 7 у тестовий реєстр імпортовано синтетичні завдання у справжній структурі ключів TaskCache (файл test/taskcache_fixture.reg), '
       'а для розділу 4 - кілька тестових записів автозавантаження (test/startup_fixture.reg). На справжньому Windows утиліта читає реальні записи; код не змінюється.')
d.code('Л.р.4/\n'
       '├── RegTool/\n'
       '│   ├── main.cpp           - точка входу, режими командного рядка\n'
       '│   ├── RegUtil.cpp/.h     - спільні функції: шляхи ключів, перелічення, подання значень\n'
       '│   ├── Startup.cpp/.h     - п.4-6: автозавантаження (перелік, додавання, перевірка, видалення)\n'
       '│   ├── TaskCache.cpp/.h   - п.7: завдання планувальника з реєстру\n'
       '│   ├── RegExport.cpp/.h   - п.8: власний експорт у .reg, reg export, reg import\n'
       '│   ├── RegDemo.cpp/.h     - операції RegEdit: створення/зміна/видалення, пошук, перегляд\n'
       '│   ├── utils.cpp/.h       - вивід UTF-8, форматування, Ctrl+C\n'
       '│   └── Makefile\n'
       '├── reg/                   - .reg-файли: assoc_ttt.reg, startup_add.reg, експорти та ін.\n'
       '├── bin/RegTool.exe, test/, report/, screenshots/', size=17)
d.para('Репозиторій (гілка lab4): ' + REPO + '/tree/lab4')

# ---------------------------------------------------------------- 1 theory
d.h1('Завдання 1. Системний реєстр: призначення та структура')
d.h2('1.1. Що таке системний реєстр')
d.para('Системний реєстр Windows - ієрархічна база даних налаштувань операційної системи, драйверів, служб, програм і користувачів. Він замінив розрізнені INI-файли (win.ini, system.ini) і зберігає: конфігурацію апаратури та драйверів, '
       'параметри служб, асоціації типів файлів, налаштування інтерфейсу й програм, відомості про облікові записи (SAM), автозавантаження та завдання планувальника. Фізично реєстр складається з файлів-вуликів (hive): SYSTEM, SOFTWARE, SAM, SECURITY, DEFAULT '
       '(у C:\\Windows\\System32\\config) та NTUSER.DAT для кожного користувача (в його профілі); лише частина HKEY_* - віртуальні представлення, які створюються під час роботи.')
d.h2('1.2. Логічна структура: hive → ключ → підключ → значення')
d.para('Реєстр організований як дерево. **Кореневі розділи (hive у логічному розумінні)** містять **ключі** (аналог каталогів), ключі - **підключі** (вкладені ключі) і **значення** (параметри: ім’я + тип + дані, аналог файлів). '
       'Кожен ключ має необов’язкове значення «за замовчуванням» (у .reg-файлах позначається @). Приклад шляху: HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run - корінь HKEY_CURRENT_USER, ключ Software, підключі Microsoft → Windows → CurrentVersion → Run; значення цього ключа - програми автозавантаження.')
d.h2('1.3. Основні гілки')
d.table(['Гілка', 'Скорочення', 'Призначення'], [
    ['HKEY_LOCAL_MACHINE', 'HKLM', 'налаштування, спільні для всього комп’ютера: апаратура (HARDWARE), безпека (SAM, SECURITY), програми (SOFTWARE), служби та драйвери (SYSTEM)'],
    ['HKEY_CURRENT_USER', 'HKCU', 'налаштування поточного користувача (профіль, Software, Environment, Control Panel); посилання на HKEY_USERS\\<SID поточного користувача>'],
    ['HKEY_CLASSES_ROOT', 'HKCR', 'асоціації розширень файлів з програмами та реєстрація COM-класів; об’єднане представлення HKLM\\Software\\Classes і HKCU\\Software\\Classes (значення користувача мають пріоритет)'],
    ['HKEY_USERS', 'HKU', 'профілі всіх завантажених користувачів, ключі за SID (S-1-5-21-…), .DEFAULT - профіль за замовчуванням'],
    ['HKEY_CURRENT_CONFIG', 'HKCC', 'поточний апаратний профіль (відмінності від стандартної конфігурації в HKLM\\SYSTEM\\CurrentControlSet\\Hardware Profiles\\Current)'],
], [2700, 1300, 5366], size=20)
d.para('У 64-бітній Windows ключ HKLM\\Software має два представлення: 64-бітне і 32-бітне (HKLM\\Software\\WOW6432Node), яке бачать 32-бітні програми; програма RegTool читає обидва (KEY_WOW64_64KEY / KEY_WOW64_32KEY).')
d.h2('1.4. Типи значень')
d.table(['Тип', 'Код', 'Опис', 'Приклад у .reg'], [
    ['REG_SZ', '1', 'рядок Unicode, що закінчується нулем', '"Text"="значення"'],
    ['REG_EXPAND_SZ', '2', 'рядок зі змінними середовища, які розкриваються при читанні', '"Path"=hex(2):25,00,…'],
    ['REG_BINARY', '3', 'довільна послідовність байтів', '"Bytes"=hex:de,ad,be,ef'],
    ['REG_DWORD', '4', '32-бітне ціле (little-endian)', '"Number"=dword:00000005'],
    ['REG_DWORD_BIG_ENDIAN', '5', '32-бітне ціле (big-endian)', 'hex(5):…'],
    ['REG_LINK', '6', 'символічне посилання на інший ключ', 'hex(6):…'],
    ['REG_MULTI_SZ', '7', 'масив рядків, розділених нулем, із подвійним нулем у кінці', '"List"=hex(7):…'],
    ['REG_QWORD', '11 (0xB)', '64-бітне ціле', '"Big"=hex(b):88,77,…'],
    ['REG_NONE, REG_RESOURCE_LIST та ін.', '0, 8…', 'службові типи для драйверів і апаратних ресурсів', 'hex(0):…'],
], [2400, 900, 3500, 2566], size=20)

# ---------------------------------------------------------------- 2 regedit
d.h1('Завдання 2. Утиліта RegEdit')
d.para('RegEdit запускається командою regedit (Win+R) або з меню «Пуск»; зліва - дерево розділів, справа - значення вибраного ключа (ім’я, тип, дані), знизу в рядку стану - повний шлях. Для змін у HKLM потрібні права адміністратора. '
       'Нижче описано операції та показано їх виконання у RegEdit (Wine) і ті самі дії програмою RegTool (розділ 5).')
d.table(['Операція', 'Як виконати в RegEdit', 'Аналог у RegTool / WinAPI'], [
    ['Пошук', 'Правка → Знайти (Ctrl+F): вводимо текст, відзначаємо «Ключі», «Імена значень», «Вміст значень»; F3 - наступний збіг', 'RegTool --search текст [ключ]; RegEnumKeyEx + RegEnumValue'],
    ['Створення ключа', 'ПКМ на ключі → Створити → Розділ', 'RegCreateKeyEx'],
    ['Створення параметра', 'ПКМ у правій панелі → Створити → Рядковий / DWORD / QWORD / Двійковий / Багаторядковий / Розширюваний параметр', 'RegSetValueEx'],
    ['Редагування', 'Подвійне натискання на параметрі → змінити дані → OK', 'RegSetValueEx (повторно)'],
    ['Видалення', 'Виділити параметр/розділ → Delete → підтвердити', 'RegDeleteValue / RegDeleteKeyEx'],
    ['Експорт у .reg', 'Файл → Експорт… (вибрати гілку й файл)', 'RegTool --export; reg export'],
    ['Імпорт .reg', 'Файл → Імпорт…; або подвійне натискання на .reg; або reg import файл.reg', 'RegTool --import; reg import'],
], [1900, 4300, 3166], size=20)
d.para('**Формат .reg-файлу (версія 5.00).** Перший рядок - «Windows Registry Editor Version 5.00»; далі розділи у квадратних дужках і параметри: `"ім’я"="рядок"`, `@="значення за замовчуванням"`, `"ім’я"=dword:0000000a`, '
       '`"ім’я"=hex:aa,bb,cc`, `"ім’я"=hex(2|7|b):…` для інших типів (байти UTF-16LE); символи `\\` і `"` у рядках екрануються зворотним слешем; `[-ключ]` видаляє розділ, `"ім’я"=-` - параметр. Файл зберігається у UTF-16LE (з BOM) або ANSI.')
shot(d, '15_regedit_find.png', 'Рис. 1. RegEdit: пошук (Ctrl+F) тексту «MyAutoStart» - знайдено параметр у HKCU\\...\\Run.')
shot(d, '11_regedit_lab_demo.png', 'Рис. 2. RegEdit: ключ HKCU\\Software\\LabRegistry\\Demo - параметри всіх основних типів, створені програмою.')

# ---------------------------------------------------------------- 3 startup keys
d.h1('Завдання 3. Розділи автозавантаження (Startup)')
d.table(['Ключ реєстру', 'Область дії', 'Особливості'], [
    ['HKLM\\Software\\Microsoft\\Windows\\CurrentVersion\\Run', 'усі користувачі', 'програми запускаються при кожному вході будь-якого користувача; потрібні права адміністратора для запису'],
    ['HKLM\\Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce', 'усі користувачі', 'запис виконується один раз і видаляється системою (до запуску); префікс «!» - видаляти після запуску, «*» - запускати і в безпечному режимі'],
    ['HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Run', 'поточний користувач', 'запис без прав адміністратора - типове місце для програм користувача (OneDrive, месенджери)'],
    ['HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce', 'поточний користувач', 'одноразовий запуск при наступному вході'],
    ['HKLM\\Software\\Microsoft\\Windows\\CurrentVersion\\RunServices (RunServicesOnce)', 'усі користувачі', 'застарілі ключі Windows 9x для служб; у сучасних системах - лише для сумісності'],
    ['HKLM\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run', '32-бітні програми на x64', 'дзеркальний ключ 32-бітного представлення'],
    ['…\\Policies\\Explorer\\Run (HKLM та HKCU)', 'за груповою політикою', 'програми, задані політикою «Запускати ці програми під час входу»'],
], [4100, 1900, 3366], size=20)
d.para('Поза реєстром автозавантаження також забезпечують: папки «Автозавантаження» (shell:startup та shell:common startup), служби (HKLM\\SYSTEM\\CurrentControlSet\\Services), Планувальник задач (розділ 7), ключі Winlogon (Shell, Userinit) та інші; '
       'повний огляд дають утиліти Autoruns та msconfig.')

# ---------------------------------------------------------------- 4 program
d.h1('Завдання 4. Програма RegTool')
d.para('RegTool - консольна утиліта на WinAPI. Режими запуску:')
d.table(['Команда', 'Що виконує', 'Пункт'], [
    ['RegTool --startup', 'перелік автозавантаження: ім’я параметра, шлях, джерело (HKLM / HKCU), ключ', '4'],
    ['RegTool --startup-add [ім’я] [шлях]', 'додати запис у HKCU\\...\\Run (за замовчуванням MyAutoStartApp = WINWORD.EXE)', '5'],
    ['RegTool --startup-verify / --startup-demo', 'перевірити запис; повний сценарій «до → додати → після → перевірка»', '6'],
    ['RegTool --startup-remove [ім’я]', 'видалити запис (RegDeleteValue)', '-'],
    ['RegTool --tasks', 'завдання планувальника з реєстру', '7'],
    ['RegTool --export ключ файл.reg', 'експорт розділу (власна генерація .reg)', '8 (варіант 1)'],
    ['RegTool --export-cmd ключ файл.reg', 'reg export через system', '8 (варіант 2)'],
    ['RegTool --import файл.reg', 'reg import', '9'],
    ['RegTool --demo / --demo-clean', 'створення/зміна/видалення ключів і параметрів (дії RegEdit)', '2'],
    ['RegTool --query ключ; --search текст [ключ]', 'перегляд ключа; пошук', '2'],
], [3700, 4500, 1166], size=20)
d.h2('Глобальні змінні, константи та структури')
d.table(['Ім’я', 'Тип / файл', 'Призначення'], [
    ['g_lStop', 'volatile LONG, utils.cpp', 'прапорець зупинки (Ctrl+C)'],
    ['g_aRoots[]', 'static const ROOTDEF[], RegUtil.cpp', 'таблиця кореневих розділів: короткі (HKCU) та повні (HKEY_CURRENT_USER) імена та дескриптори; використовується ParseKeyPath'],
    ['g_aKeys[]', 'static const STARTKEY[], Startup.cpp', 'перелік ключів автозавантаження (корінь, підключ, джерело HKLM/HKCU)'],
    ['g_nKeys, g_nValues', 'static int, RegExport.cpp', 'лічильники експортованих ключів і значень'],
    ['g_nFound', 'static int, RegDemo.cpp', 'лічильник збігів пошуку (обмеження 100)'],
    ['RUN_KEY, TASKCACHE_SUB, DEMO_KEY', 'макроси', 'шляхи ключів Run, Schedule\\TaskCache та демонстраційного розділу'],
    ['VALUEENTRY {wszName, dwType, abData}', 'struct, RegUtil.h', 'значення реєстру (ім’я, тип, сирі дані)'],
    ['ACTION {wType, wszCommand, wszArgs, wszWorkDir}', 'struct, TaskCache.cpp', 'розібрана дія завдання планувальника'],
], [3300, 2900, 3166], size=20)
d.para('Іменування за угорською нотацією: префікси h (дескриптор ключа), wsz (рядок wchar_t), lp (вказівник), a (масив), ab (масив байтів), dw (DWORD), n (ціле), ve (структура значення), l/lRes (LONG - код результату функції реєстру), g_ - глобальні змінні.')
d.h2('Методи та прийоми')
d.bullet('**Перелічення.** Розміри буферів беруться з RegQueryInfoKey (максимальні довжини імені підключа, імені та даних значення), цикл RegEnumKeyEx/RegEnumValue з dwIndex = 0,1,2… до ERROR_NO_MORE_ITEMS.')
d.bullet('**Unicode-версії.** Усі функції викликаються у W-варіанті; рядки REG_SZ обробляються як wchar_t з обов’язковим кінцевим нулем (розмір у RegSetValueEx = (довжина + 1) × 2 байти).')
d.bullet('**Подання 32/64 біти.** Для HKLM ключі читаються двічі: KEY_WOW64_64KEY та KEY_WOW64_32KEY; джерело в таблиці позначається «HKLM [64-біт]» / «[32-біт]».')
d.bullet('**REG_EXPAND_SZ.** Перед виведенням шляхи розкриваються ExpandEnvironmentStrings.')
d.bullet('**Планувальник із реєстру.** GUID завдання (ключ у Tasks) зіставляється з гілкою Tree (там у значенні Id - GUID, а ім’я підключів утворює шлях завдання); опис і автор читаються з Tasks\\{GUID}, ресурсні рядки @…dll,-N розкриваються SHLoadIndirectString; '
         'двійкове значення Actions розбирається за структурою (версія, рядок-контекст, запис дії 0x6666 з командою, аргументами й робочим каталогом; з запасним варіантом - вибір UTF-16 рядків); тригер визначається за наявністю GUID у гілках Boot, Logon, Plain, Maintenance та за двійковим значенням Triggers.')
d.bullet('**Експорт .reg.** Рекурсивний обхід: [шлях] → усі значення (типи SZ/DWORD - читабельно, інші - hex(тип): з переносами рядків «\\» як у regedit) → підключі; файл записується у UTF-16LE з BOM. Результат побайтово збігається з reg export.')
d.bullet('**Аргументи.** Командний рядок читається через GetCommandLineW + CommandLineToArgvW, тому шляхи й ключі з кирилицею не спотворюються.')

# ---------------------------------------------------------------- 5 api
d.h1('Завдання 5. Опис використаних функцій WinAPI', pagebreak=True)
d.para('Розбір за шаблоном: тип значення, що повертається; його зміст; параметри; дія; особливості; для параметрів-констант - споріднені константи. Функції реєстру повертають код помилки безпосередньо (0 = ERROR_SUCCESS).')
for i, a in enumerate(API, 1):
    d.h2(f'5.{i}. {a["name"]}')
    d.label('Синтаксис')
    d.code(a['syntax'], size=17)
    d.para(f'**Тип значення, що повертається:** {a["ret"]}')
    d.para(f'**Що воно означає:** {a["meaning"]}')
    d.para('**Параметри:**')
    for n, t, m in a['params']:
        d.bullet(f'`{n}` ({t}) - {m}')
    d.para(f'**Що виконує функція:** {a["does"]}')
    d.para(f'**Особливості:** {a["notes"]}')
    for grp, items in a['consts']:
        d.para(f'**Константи ({grp}):**')
        for c, t in items:
            d.bullet(f'`{c}` - {t}')

# ---------------------------------------------------------------- 6 startup results
d.h1('Завдання 6. Перелік автозавантаження та додавання програми (пп. 4-6)', pagebreak=True)
d.para('Спершу виведено початковий стан (п. 4). Тестове середовище містить записи HKLM Run/RunOnce (64- і 32-бітний ключі) та HKCU Run/RunOnce. '
       'Для кожного запису показано джерело, ім’я параметра, шлях програми і назву ключа; ключі, яких немає або які порожні, відзначаються окремим рядком.')
d.code(logtxt('startup_demo.txt').split('КРОК 2')[0].replace('КРОК 1 (п.4): початковий стан автозавантаження\n', '').strip(), size=15, per_row=60)
shot(d, '20_startup_before.png', 'Рис. 3. п.4: початковий список автозавантаження (RegOpenKeyEx / RegEnumValue / RegCloseKey).')
d.para('**П. 5.** Додається програма: ключ HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Run, параметр «MyAutoStartApp», тип REG_SZ, дані - шлях до WINWORD.EXE у лапках (шлях містить пробіли). Використано RegCreateKeyEx (гарантує наявність ключа) і RegSetValueEx.')
d.code('const wchar_t *wszPath = L"\\"C:\\\\Program Files\\\\Microsoft Office\\\\root\\\\Office16\\\\WINWORD.EXE\\"";\n'
       'RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Run", 0, NULL,\n'
       '                REG_OPTION_NON_VOLATILE, KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &hKey, &dwDisp);\n'
       'RegSetValueExW(hKey, L"MyAutoStartApp", 0, REG_SZ, (const BYTE *)wszPath,\n'
       '               (DWORD)((wcslen(wszPath) + 1) * sizeof(wchar_t)));\n'
       'RegCloseKey(hKey);', size=16)
sd = logtxt('startup_demo.txt')
i = sd.index('КРОК 2')
d.para('**П. 6.** Повторне читання ключів і перевірка (RegQueryValueEx): запис присутній, тип REG_SZ, значення збігається з вхідним шляхом.')
d.code(sd[i:].split('КРОК 3')[0].strip() + '\n...\n' + sd[sd.index('КРОК 4'):].strip(), size=15, per_row=60)
shot(d, '21_startup_add_verify.png', 'Рис. 4. пп.5-6: додавання, повторний перелік (з’явився рядок MyAutoStartApp) і перевірка значення.')
shot(d, '10_regedit_run_key.png', 'Рис. 5. RegEdit: ключ HKCU\\...\\CurrentVersion\\Run - параметр MyAutoStartApp (REG_SZ) зі шляхом до WINWORD.EXE.')
d.label('Файл reg/startup_add.reg - той самий запис в «ручному» варіанті (імпорт у RegEdit) і startup_remove.reg для його видалення')
d.code(regfile('startup_add.reg') + '\n\n' + regfile('startup_remove.reg'), size=17)

# ---------------------------------------------------------------- 7 tasks
d.h1('Завдання 7. Завдання планувальника задач, прочитані з реєстру')
d.para('Читання виконується лише із реєстру (без COM API Task Scheduler) з ключів HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Schedule\\TaskCache\\Tasks (всі користувачі) та HKEY_USERS\\<SID>\\…\\TaskCache\\Tasks (поточний користувач). '
       'SID отримується через OpenProcessToken + GetTokenInformation(TokenUser) + ConvertSidToStringSid. Структура TaskCache:')
d.table(['Ключ / значення', 'Зміст'], [
    ['TaskCache\\Tasks\\{GUID}', 'одне завдання; значення Path, URI (шлях у планувальнику), Description, Author, Date, Actions, Triggers (двійкові), Version…'],
    ['TaskCache\\Tree\\<шлях завдання>', 'дерево папок і завдань; значення Id містить GUID завдання (за ним з’єднується з Tasks)'],
    ['Actions (REG_BINARY)', 'що виконувати: версія, контекст, дії (тип 0x6666 - запуск програми: команда, аргументи, робочий каталог)'],
    ['Triggers (REG_BINARY)', 'розклад/умови запуску у двійковому вигляді'],
    ['TaskCache\\Boot, Logon, Plain, Maintenance \\{GUID}', 'категорія тригера: завантаження системи, вхід користувача, звичайний (розклад/подія), обслуговування'],
], [3500, 5866], size=20)
d.code('\n'.join(logtxt('tasks.txt').splitlines()[:48]), size=15, per_row=60)
shot(d, '22_tasks.png', 'Рис. 6. Завдання планувальника, прочитані з реєстру: ID, шлях, опис, виконуваний файл, аргументи, тригер.')
d.para('Поле «Тригер»: вказано категорію (за гілкою) та розмір двійкового значення Triggers; докладне розшифрування розкладу (час, періодичність) - недокументований двійковий формат, повний розбір можливий лише через COM API, тому в роботі наведено категорію. '
       'Структура Actions розбирається за описаним форматом із перевіркою меж; якщо формат не збігається - виводяться UTF-16 рядки з двійкових даних. '
       'У тестовому реєстрі завдання синтетичні (див. розділ 0); на реальному Windows (з правами читання HKLM) виводяться системні завдання (Defrag, UpdateOrchestrator, OneDrive тощо) і завдання користувача.')

# ---------------------------------------------------------------- 8 export
d.h1('Завдання 8. Створення копії розділу реєстру у файл .reg', pagebreak=True)
d.para('Реалізовано обидва варіанти. **Варіант 1** - самостійна генерація: RegOpenKeyEx → RegEnumValue (усі значення) → форматування тексту → RegEnumKeyEx (підключі) → рекурсія; текст починається з «Windows Registry Editor Version 5.00», '
       'записується у файл у UTF-16LE з BOM. **Варіант 2** - виклик системної команди `reg export ключ файл /y` через _wsystem. Експортується розділ HKCU\\Software\\LabRegistry, створений програмою (значення всіх типів і підключ).')
d.label('Ключова функція генерації рядка значення (RegExport.cpp)')
d.code('static std::wstring ValueLine(const VALUEENTRY &ve) {\n'
       '  std::wstring wszName = ve.wszName.empty() ? L"@" : L"\\"" + Escape(ve.wszName) + L"\\"";\n'
       '  switch (ve.dwType) {\n'
       '    case REG_SZ:    return wszName + L"=\\"" + Escape(string_data) + L"\\"";\n'
       '    case REG_DWORD: return wszName + L"=dword:%08lx";            /* 8 hex-цифр */\n'
       '  }\n'
       '  if (ve.dwType == REG_BINARY) return HexBytes(wszName + L"=hex:", ve.abData);\n'
       '  return HexBytes(wszName + L"=hex(<тип>):", ve.abData);        /* EXPAND_SZ=2, MULTI_SZ=7, QWORD=b ... */\n'
       '}', size=16)
d.label('Файл reg/demo_export.reg (створений RegTool --export)')
d.code(regfile('demo_export.reg'), size=15, per_row=60)
d.para(logtxt('export_compare.txt') + '. Вивід програми:')
d.code(logtxt('export_own.txt') + '\n' + logtxt('export_cmd.txt'), size=15, per_row=60)
shot(d, '24_export_reg.png', 'Рис. 7. Експорт розділу двома способами.')
shot(d, '23_demo_registry_ops.png', 'Рис. 8. Створення, читання, редагування й видалення ключів і параметрів (RegCreateKeyEx, RegSetValueEx, RegQueryValueEx, RegDeleteValue).')
d.label('Експорт ключа автозавантаження HKCU\\...\\Run (reg/run_export.reg)')
d.code(regfile('run_export.reg'), size=16)

# ---------------------------------------------------------------- 9 assoc
d.h1('Завдання 9. REG-файл для асоціації файлів .ttt з Блокнотом')
d.label('Файл reg/assoc_ttt.reg')
d.code(regfile('assoc_ttt.reg'), size=18)
d.para('Файл створюється вручну (Блокнот, збереження як assoc_ttt.reg у кодуванні ANSI/UTF-16). Рядок [HKEY_CLASSES_ROOT\\.ttt] з @="tttfile" зв’язує розширення .ttt з типом tttfile, а '
       '[HKEY_CLASSES_ROOT\\tttfile\\shell\\open\\command] із @="notepad.exe %1" описує команду «Відкрити» - %1 підставляється шляхом до файлу. Імпорт - подвійним натисканням на файл (підтвердження UAC), '
       'через контекстне меню «Злиття» або командою `reg import assoc_ttt.reg`. Для скасування - reg/assoc_ttt_remove.reg ([-HKEY_CLASSES_ROOT\\.ttt], [-HKEY_CLASSES_ROOT\\tttfile]).')
d.code(logtxt('assoc_import.txt') + '\n' + logtxt('assoc_query.txt'), size=16)
shot(d, '25_assoc_ttt.png', 'Рис. 9. Імпорт assoc_ttt.reg командою reg import і перевірка ключів RegTool --query.')
shot(d, '12_regedit_ttt.png', 'Рис. 10. RegEdit: HKEY_CLASSES_ROOT\\.ttt, значення за замовчуванням = tttfile.')
shot(d, '13_regedit_ttt_command.png', 'Рис. 11. RegEdit: HKEY_CLASSES_ROOT\\tttfile\\shell\\open\\command, значення = notepad.exe %1.')
d.label('Файл reg/regedit_demo_import.reg - демонстраційний імпорт у RegEdit')
d.code(regfile('regedit_demo_import.reg'), size=17)
d.label('Пошук програмою (аналог Ctrl+F)')
d.code(logtxt('search.txt'), size=16)

# ---------------------------------------------------------------- 10
d.h1('Висновки')
d.para('Вивчено призначення і структуру системного реєстру Windows (hive → ключ → підключ → значення, п’ять кореневих розділів, типи значень), операції RegEdit (пошук, створення, редагування, видалення, експорт та імпорт .reg). '
       'Розроблено утиліту RegTool на WinAPI: вона перелічує автозавантаження (HKLM/HKCU Run, RunOnce, RunServices; 64- і 32-бітні представлення), додає запис MyAutoStartApp у HKCU\\...\\Run і підтверджує його повторним читанням, '
       'виводить завдання планувальника безпосередньо з реєстру (TaskCache) разом із SID користувача, експортує довільний розділ у .reg власною генерацією (результат ідентичний reg export) і демонструє створення, зміну та видалення ключів і параметрів. '
       'Створено й імпортовано .reg-файл асоціації .ttt з Блокнотом. Практично підтверджено: функції реєстру повертають код помилки безпосередньо, розміри даних задаються в байтах, рядки передаються разом із нулем, '
       'а для коректного читання HKLM у x64 слід враховувати два представлення реєстру.')
d.para('Посилання на роботу - ' + REPO + '/tree/lab4')

# ---------------------------------------------------------------- appendix
d.h1('Додаток А. Тексти програм', pagebreak=True)
files = ['main.cpp', 'utils.h', 'utils.cpp', 'RegUtil.h', 'RegUtil.cpp', 'Startup.h', 'Startup.cpp', 'TaskCache.h', 'TaskCache.cpp',
         'RegExport.h', 'RegExport.cpp', 'RegDemo.h', 'RegDemo.cpp', 'Makefile']
for n, fn in enumerate(files, 1):
    d.h2(f'А.{n}. {fn}')
    d.code(read(os.path.join(SRC, fn)).rstrip('\n'), size=15, per_row=55)

# ---------------------------------------------------------------- assembly
if os.path.exists(BUILD):
    shutil.rmtree(BUILD)
with zipfile.ZipFile(TPL) as z:
    z.extractall(BUILD)
doc_xml = read(os.path.join(BUILD, 'word/document.xml'))
open(os.path.join(BUILD, 'word/document.xml'), 'w', encoding='utf8').write(d.render(doc_xml))
for f in ('footer2.xml', 'footer3.xml'):
    p = os.path.join(BUILD, 'word', f)
    open(p, 'w', encoding='utf8').write(read(p).replace('Піонтківський В. І.', 'Власенко О.').replace('Лр7', 'Лр4'))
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
