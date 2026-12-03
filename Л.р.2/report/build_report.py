# -*- coding: utf-8 -*-
"""Складає звіт ГрицайДенис_СМП_ЛР_2.docx на основі шаблону ЛР (рамка + штамп)."""
import os, shutil, subprocess, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docxlib import Doc
from cmd_ref import INTERNAL, EXTERNAL, POWERSHELL

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TPL = '/home/denys/Навчання/3курс/1семестр/ЛМІ/ГрицайДенис_ЛР_7.docx'
OUT = os.path.join(ROOT, 'ГрицайДенис_СМП_ЛР_2.docx')
BUILD = '/tmp/claude-1000/report_build2'
REPO = 'https://github.com/dnskxead/System-and-Network-Programming'
SH = os.path.join(ROOT, 'screenshots')


def read(p):
    return open(p, encoding='utf8').read()


def log(name, pick=None, maxlines=None):
    p = os.path.join(HERE, 'logs', name)
    lines = [l.rstrip() for l in read(p).splitlines() if l.strip()]
    if pick:
        lines = [l for l in lines if pick(l)]
    if maxlines:
        lines = lines[:maxlines]
    return '\n'.join(lines)


def only_log(l):
    return l.startswith('[')


d = Doc()
d.title('Лабораторна робота 2')
d.title('Тема № 2. Виконання дій у системі за допомогою скриптів (Batch / CMD)')
d.para('Мета: навчитися автоматизувати системні операції за допомогою пакетних файлів; ознайомитися з внутрішніми та зовнішніми командами Windows CMD; '
       'навчитися працювати з аргументами командного рядка та log-файлами; отримати практичні навички аналізу процесів, роботи з файлами та каталогами, '
       'архівування, перевірки мережної доступності, взаємодії з іншими комп’ютерами та моніторингу стану системи.')
d.h1('Хід роботи')

# ---------------------------------------------------------------- 0
d.h1('Завдання 0. Призначення роботи, склад і середовище')
d.para('Розроблено пакетний файл lab.cmd, який приймає шість аргументів командного рядка та виконує 16 кроків обслуговування системи: ведення журналу, синхронізацію часу з NTP, '
       'зупинку процесу, очищення й архівування каталогу, копіювання та ротацію архівів, перевірку Internet і локальної мережі, віддалене вимкнення комп’ютера, '
       'контроль розміру журналу та дисків, збереження systeminfo й налаштування автозапуску.')
d.table(['Файл', 'Призначення'], [
    ['lab.cmd', 'головний скрипт (кроки 1-15)'],
    ['install_task.cmd', 'крок 16: створення завдання Планувальника (schtasks /create)'],
    ['ipon.txt', 'перелік IP-адрес для перевірки доступності (крок 12)'],
    ['test/', 'тестовий стенд: заглушки powershell/forfiles/shutdown для запуску у Wine, run_tests.sh'],
    ['report/, screenshots/', 'генератор звіту, журнали виконання, знімки екрана'],
], [3000, 6366])
d.para('Скрипт розрахований на Windows 10/11 (cmd.exe, Windows PowerShell 5.1). Запуск і перевірка виконані під Wine 10 на Linux із віртуальним дисплеєм; '
       'оскільки Wine не містить PowerShell, forfiles і справжнього shutdown, на час перевірки використано невеликі програми-заглушки (каталог test/shims): вони підміняють лише ці три команди '
       '(Get-Date / Compress-Archive / Send-MailMessage, forfiles, shutdown), усе інше виконують справжні cmd.exe, tasklist, taskkill, ping, net, arp, wmic, systeminfo. '
       'Команда w32tm у Wine відсутня, тому у журналі зафіксовано гілку «час НЕ оновлено». Заглушка shutdown не вимикає жодного комп’ютера, а лише записує аргументи виклику. '
       'На справжньому Windows заглушки не використовуються.')
d.para('Репозиторій (гілка lab2): ' + REPO + '/tree/lab2')

# ---------------------------------------------------------------- 1 theory
d.h1('Завдання 1. Теоретичні відомості')
d.h2('1.1. Пакетні файли Windows (Batch / CMD)')
d.para('Пакетний файл (.cmd або .bat) - текстовий файл із командами інтерпретатора cmd.exe, які виконуються по рядках. Команди бувають **внутрішніми** (вбудовані в cmd.exe: echo, set, if, for, copy, del, type, dir…) і **зовнішніми** (окремі програми: tasklist, ping, shutdown, forfiles…). '
       'Розширення .cmd на відміну від .bat встановлює ERRORLEVEL лише після успішних команд, яким він змінюється.')
d.bullet('**Синтаксис.** Один рядок - одна команда; `@echo off` вимикає показ команд; `rem` - коментар; `&`, `&&`, `||` - послідовне, умовне виконання; `^` - екранування спецсимволів; `%%` - символ відсотка; мітки `:name` і `goto`, `call :name` - підпрограми, `exit /b` - вихід.')
d.bullet('**Змінні.** Аргументи скрипта `%1`…`%9`, `%0` (ім’я скрипта); модифікатори `%~1` (без лапок), `%~dp0` (диск і каталог скрипта), `%~f0`, `%~zA` (розмір файлу). Змінні середовища `set x=1`, читання `%x%`; у блоках - відкладене розкриття `!x!` (setlocal EnableDelayedExpansion). Системні: `%date%`, `%time%`, `%errorlevel%`, `%TEMP%`, `%random%`.')
d.bullet('**Умовні оператори.** `if exist файл`, `if "%a%"=="b"`, `if errorlevel N`, `if defined x`, `if not ...`, `else`; порівняння чисел - EQU, NEQ, LSS, LEQ, GTR, GEQ.')
d.bullet('**Цикли.** `for %%i in (набір) do ...`; `for /f "tokens=… delims=…"` - розбір рядків файлу/виводу команди; `/l` - числовий; `/r`, `/d` - обхід файлів/каталогів.')
d.bullet('**Перенаправлення.** `>` - запис у файл (перезапис), `>>` - дописування, `<` - читання з файлу, `2>` - потік помилок, `2>&1` - об’єднання, `|` - конвеєр, `nul` - «порожній пристрій».')
d.bullet('**Код завершення (ERRORLEVEL).** Кожна програма повертає число: 0 - успіх, інше - помилка; перевіряється `if errorlevel 1` або `%errorlevel%`.')
d.h2('1.2. Системні зовнішні команди')
d.para('tasklist і taskkill - перегляд та завершення процесів; ping - перевірка доступності вузла (ICMP); net view і arp - відомості про мережу; shutdown - вимкнення/перезавантаження (у т.ч. віддалене); '
       'wmic - інтерфейс WMI (диски, процеси, ОС); systeminfo - зведення про систему; forfiles - виконання команди для файлів за маскою та віком; w32tm - служба часу Windows. Докладний опис - у розділі 4.')
d.h2('1.3. PowerShell у batch-файлах')
d.para('Із cmd можна викликати `powershell -NoProfile -Command "..."` для задач, які складно виконати засобами cmd: форматування дат незалежно від локалі (Get-Date), створення ZIP (Compress-Archive), надсилання пошти (Send-MailMessage), '
       'відомості про диски (Get-PSDrive). Код завершення PowerShell передається в ERRORLEVEL. Для розбору виводу PowerShell використовується `for /f ... in (\'powershell ...\')`.')
d.h2('1.4. NTP і синхронізація часу')
d.para('NTP (Network Time Protocol, UDP 123) синхронізує годинники комп’ютерів із серверами точного часу (pool.ntp.org, time.windows.com). У Windows цим займається служба Windows Time (W32Time); команда `w32tm /resync` змушує її негайно виконати синхронізацію. '
       'Альтернатива - `net time \\\\сервер /set /y` (час із SMB-сервера). Потрібні права адміністратора.')
d.h2('1.5. Архівація та перевірка дисків')
d.para('Compress-Archive створює ZIP (алгоритм Deflate) у PowerShell 5.1; зовнішні архіватори (7-Zip: `7z a archive.zip *`, WinRAR) дають більше можливостей, але потребують встановлення - у цій роботі використано лише вбудований Compress-Archive. '
       'Стан дисків читається через `wmic logicaldisk get size,freespace,caption` або Get-PSDrive; значення подаються в байтах (для обчислень у cmd, що має лише 32-бітну арифметику, переводяться в МБ).')

# ---------------------------------------------------------------- 2 args + example
d.h1('Завдання 2. Аргументи та приклад запуску')
d.table(['Аргумент', 'Змінна у скрипті', 'Значення'], [
    ['%1', 'szLog', 'назва log-файлу'],
    ['%2', 'szSrcDir', 'каталог із файлами для регулярного архівування'],
    ['%3', 'szProcName', 'ім’я процесу, який треба завершити'],
    ['%4', 'szArchDir', 'каталог, куди копіюється створений архів'],
    ['%5', 'szTargetIp', 'IP-адреса комп’ютера, який треба вимкнути'],
    ['%6', 'nLogMaxKb', 'максимальний розмір log-файлу, КБ'],
], [1700, 2500, 5166])
d.para('Додаткові змінні (для пошти): szSmtpServer, szMailFrom, szMailTo, nSmtpPort; облікові дані SMTP - змінні середовища SMTP_USER, SMTP_PASS. Значення за замовчуванням - заглушка smtp.example.com: лист у такому разі не надсилається, а в log записується відповідне повідомлення.')
d.label('Приклад запуску')
d.code('lab.cmd lab.log d:\\baza xx.exe d:\\archive 192.168.1.2 500', size=20)
d.label('Запуск зі зміною параметрів пошти')
d.code('set szSmtpServer=smtp.gmail.com\nset szMailFrom=lab2@gmail.com\nset szMailTo=admin@gmail.com\nset SMTP_USER=lab2@gmail.com\nset SMTP_PASS=********\nlab.cmd lab.log d:\\baza xx.exe d:\\archive 192.168.1.2 500', size=18)
d.label('Створення завдання Планувальника (крок 16)')
d.code('install_task.cmd lab.log d:\\baza xx.exe d:\\archive 192.168.1.2 500', size=20)
d.para('Усередині install_task.cmd виконується команда створення завдання (щоденно о 02:00 з найвищими правами):')
d.code('schtasks /create /tn "Lab2_Backup" /sc daily /st 02:00 /rl highest /f ^\n  /tr "cmd /c cd /d \\"C:\\lab2\\" && lab.cmd \\"lab.log\\" \\"d:\\baza\\" xx.exe \\"d:\\archive\\" 192.168.1.2 500"', size=18)
d.para('Перевірка завдання: `schtasks /query /tn Lab2_Backup /v /fo list`; позачерговий запуск: `schtasks /run /tn Lab2_Backup`; видалення: `schtasks /delete /tn Lab2_Backup /f`. '
       'У графічному Планувальнику завдань (taskschd.msc) воно з’являється у «Бібліотеці планувальника завдань» з іменем Lab2_Backup, тригер - «Щодня о 02:00», дія - «Запуск програми: cmd».')

# ---------------------------------------------------------------- 3 steps
d.h1('Завдання 3. Алгоритм: що виконує скрипт покроково')
d.table(['Крок', 'Дія', 'Реалізація'], [
    ['1', 'log-файл: перевірка, створення, перший запис', '`if not exist` → `type nul > log`; :Log записує «[дата час] Файл з ім’ям … відкрито або створено»'],
    ['2', 'NTP', '`w32tm /resync /force`; у log старий і оновлений час, ERRORLEVEL → «успішно / НЕ оновлено»'],
    ['3', 'Список процесів', '`tasklist >> log`'],
    ['4', 'Завершення процесу %3', 'пошук імені в `tasklist /NH` (цикл for /f) → `taskkill /IM … /F` → запис результату'],
    ['5', 'Видалення *.TMP та temp*', '`for /f` по `dir /b /a-d` (2 маски) → `del /f /q`; лічильник nDelCnt'],
    ['6', 'ZIP і копіювання', 'PowerShell Compress-Archive → YYYYMMDD-HHMMSS.zip у каталозі скрипта → `copy` у %4'],
    ['7', 'Архів за попередній день', '`dir /b %4\\YYYYMMDD-*.zip`; немає → log + e-mail'],
    ['8', 'Архіви старші 30 днів', '`forfiles /D -30 /P %4 /M *.zip /C "cmd /c del @file"`; підрахунок до/після'],
    ['9', 'Internet', '`ping -n 1 8.8.8.8 | find "TTL="`'],
    ['10', 'Комп’ютер %5', '`ping`; доступний → `shutdown /m \\\\%5 /s /t 0`; результат у log'],
    ['11', 'Комп’ютери мережі', '`net view`, `arp -a` у log'],
    ['12', 'IP з ipon.txt', '`for /f` + `ping -n 1`; недоступні → log + e-mail'],
    ['13', 'Розмір log', '`%~zA` / 1024 порівняно з %6; більше → log + e-mail'],
    ['14', 'Диски', '`wmic logicaldisk get caption,freespace,size` (запасно Get-PSDrive) → таблиця в МБ і %'],
    ['15', 'systeminfo', '`systeminfo > systeminfo-YYYYMMDD-HHMMSS.txt` у каталозі скрипта (%~dp0)'],
    ['16', 'Автозапуск', 'install_task.cmd → `schtasks /create`'],
], [800, 3200, 5366], size=20)
d.para('Службові прийоми: усі повідомлення виводяться і на екран, і в log (підпрограма :Log, перенаправлення `>>`); мітка часу береться з Get-Date (запасний варіант - `wmic os get localdatetime`); '
       'помилки в окремому кроці не зупиняють скрипт (кожен результат фіксується в log, виконання йде далі); для відсутнього каталогу з аргументу 2 кроки 5-6 пропускаються; '
       'аргумент 6 перевіряється на число, за відсутності шести аргументів виводиться підказка і код 1.')

# ---------------------------------------------------------------- 4 commands
d.h1('Завдання 4. Опис використаних команд', pagebreak=True)
d.para('Розбір виконано за шаблоном: значення, що повертається (код завершення); його зміст; параметри; що виконує команда; особливості; споріднені ключі.')
n = 0
d.h2('4.1. Внутрішні команди CMD')
for a in INTERNAL:
    n += 1
    d.label(f'4.1.{n}. {a["name"]}')
    d.code(a['syntax'], size=18)
    d.para(f'**Значення, що повертається:** {a["ret"]}')
    d.para(f'**Що воно означає:** {a["meaning"]}')
    d.para('**Параметри:**')
    for p, t in a['params']:
        d.bullet(f'`{p}` - {t}')
    d.para(f'**Що виконує:** {a["does"]}')
    d.para(f'**Особливості:** {a["notes"]}')
    for grp, items in a['consts']:
        d.para(f'**Споріднені ключі/оператори ({grp}):**')
        for c, t in items:
            d.bullet(f'`{c}` - {t}')
d.h2('4.2. Зовнішні команди')
n = 0
for a in EXTERNAL:
    n += 1
    d.label(f'4.2.{n}. {a["name"]}')
    d.code(a['syntax'], size=18)
    d.para(f'**Значення, що повертається:** {a["ret"]}')
    d.para(f'**Що воно означає:** {a["meaning"]}')
    d.para('**Параметри:**')
    for p, t in a['params']:
        d.bullet(f'`{p}` - {t}')
    d.para(f'**Що виконує:** {a["does"]}')
    if a['notes']:
        d.para(f'**Особливості:** {a["notes"]}')
d.h2('4.3. Команди PowerShell')
n = 0
for a in POWERSHELL:
    n += 1
    d.label(f'4.3.{n}. {a["name"]}')
    d.code(a['syntax'], size=18)
    d.para(f'**Що повертає:** {a["ret"]}')
    d.para(f'**Що виконує:** {a["does"]}')
    d.para(f'**Особливості:** {a["notes"]}')

# ---------------------------------------------------------------- 5 log fragments
d.h1('Завдання 5. Фрагменти log-файлу', pagebreak=True)
d.para('Сценарій A: усе гаразд. Каталог baza містить файли doc1.txt, report.docx, notes.txt і службові x.tmp, A.TMP, temp1.dat, Temp_old.txt; у каталозі archive лежать архів за вчора, два старих (45 та 60 днів) і свіжий; '
       'у ipon.txt - доступна адреса; процес victim.exe запущено; комп’ютер для вимкнення - 127.0.0.1 (заглушка shutdown).')
d.code(log('lab2_A.log', only_log), size=15, per_row=60)
d.para('Файли після виконання: у baza лишилися 3 файли (4 службових видалено), у archive - архів за вчора, свіжий архів і новий архів поточного запуску (два старих видалено).')
d.label('Таблиця дисків із log (рядки після «Диски»)')
disk = [l for l in read(os.path.join(HERE, 'logs', 'lab2_A.log')).splitlines()]
i = [k for k, l in enumerate(disk) if 'Диски' in l][0]
d.code('\n'.join(disk[i + 1:i + 5]), size=18)
d.para('Для процесів (крок 3) у log додається повний вивід tasklist; нижче - його початок:')
tl = [l for l in read(os.path.join(HERE, 'logs', 'lab2_A.log')).splitlines()]
i = [k for k, l in enumerate(tl) if 'tasklist' in l][0]
d.code('\n'.join(tl[i:i + 8]), size=16)
d.para('Сценарій B: аварійні ситуації. Вчорашнього архіву немає; процес absent.exe не існує; у ipon.txt - дві недоступні адреси (192.0.2.1, 192.0.2.77 з діапазону TEST-NET); '
       'комп’ютер для вимкнення 192.0.2.1 недоступний; ліміт log 1 КБ перевищено - надсилаються листи (у тестовому стенді їх приймає заглушка).')
d.code(log('lab2_B.log', only_log), size=15, per_row=60)
d.label('Листи, які надіслано (вміст mail_outbox заглушки Send-MailMessage)')
d.code(log('lab2_B_mail.txt'), size=16)
d.label('Команда віддаленого вимкнення, отримана заглушкою shutdown (сценарій A)')
d.code(log('lab2_A_shutdown.txt'), size=18)
d.label('Початок файлу systeminfo-YYYYMMDD-HHMMSS.txt (збережено у каталозі скрипта)')
d.code('\n'.join([l for l in read(os.path.join(HERE, 'logs', 'lab2_A_systeminfo.txt')).splitlines() if l.strip()][:8]), size=16)

# ---------------------------------------------------------------- 6 screenshots
d.h1('Завдання 6. Скриншоти роботи скрипта')
shots = [
    ('11_lab2_run_ok.png', 'Рис. 1. Запуск lab.cmd, сценарій A (усе гаразд): повідомлення на екрані дублюють запис у log.'),
    ('13_lab2_files_after.png', 'Рис. 2. Результат: у baza лишилися 3 файли; у archive - новий архів, вчорашній і свіжий (старі видалено); архів і systeminfo у каталозі скрипта; команда shutdown; таблиця дисків із log.'),
    ('12_lab2_run_alerts.png', 'Рис. 3. Сценарій B: немає архіву за вчора, недоступні IP, комп’ютер для вимкнення недоступний, ліміт log перевищено - надіслано листи.'),
]
for f, cap in shots:
    p = os.path.join(SH, f)
    if os.path.exists(p):
        d.image(p, 16.0, cap)
d.para('Скриншоти зроблено під час запуску у Wine з віртуальним дисплеєм (див. розділ 0); літера «і» у тексті повідомлень на знімках для сумісності кодування консолі Wine замінена візуально ідентичною латинською «i», у самому скрипті та журналах використано кирилицю. '
       'Скриншот графічного вікна Планувальника завдань у цьому середовищі отримати неможливо (немає Windows), тому для кроку 16 наведено команду створення завдання (розділ 2) та спосіб перевірки.')

# ---------------------------------------------------------------- 7 analysis
d.h1('Завдання 7. Аналіз і особливості')
d.bullet('**Права.** w32tm /resync, schtasks /rl highest та shutdown /m потребують прав адміністратора; без них у log з’являється повідомлення про невдачу, але скрипт продовжує роботу.')
d.bullet('**Локалізація дат.** Формат %date% залежить від регіональних налаштувань, тому імена архівів будуються через Get-Date -Format (з резервом wmic localdatetime), а у log-записах %date% %time% використано лише як інформаційний час.')
d.bullet('**Розмір даних.** cmd оперує 32-бітними числами, тому байти дисків переводяться в МБ відкиданням шести цифр; розмір log у КБ ділиться з %~zA (до 2 ГБ).')
d.bullet('**Безпека.** Параметри пошти й паролі не зберігаються у скрипті: беруться зі змінних середовища; вимкнення віддаленого ПК виконується лише для адреси, що явно передана аргументом 5, і лише після успішного ping.')
d.bullet('**Обмеження.** wmic відсутній у нових збірках Windows 11 - передбачено запасний варіант PowerShell; Send-MailMessage застарілий, але працює з будь-яким SMTP, що приймає з’єднання (587/STARTTLS); net view залежить від NetBIOS.')
d.bullet('**Ротація архівів.** Архіви іменуються YYYYMMDD-HHMMSS, тому наявність архіву за вчора перевіряється маскою YYYYMMDD-*.zip; архіви старші 30 днів видаляються forfiles за датою зміни файлу.')

d.h1('Висновки')
d.para('Розроблено пакетний файл lab.cmd, що за шістьма параметрами виконує всі 16 кроків завдання: веде журнал, синхронізує час, завершує процес, очищає й архівує каталог, копіює та ротує архіви, '
       'перевіряє мережу й Internet, вимикає віддалений комп’ютер, відстежує розмір журналу, диски та зберігає systeminfo; автозапуск налаштовується schtasks. '
       'Освоєно внутрішні й зовнішні команди CMD, роботу з ERRORLEVEL, циклами for /f, відкладеним розкриттям змінних, перенаправленням і підпрограмами, а також виклик PowerShell із пакетного файлу. '
       'Скрипт перевірено у двох сценаріях (штатному та з усіма аварійними гілками й поштовими сповіщеннями).')
d.para('Посилання на роботу - ' + REPO + '/tree/lab2')

# ---------------------------------------------------------------- appendix
d.h1('Додаток А. Тексти скриптів', pagebreak=True)
for title, fn in [('А.1. lab.cmd - головний скрипт', 'lab.cmd'),
                  ('А.2. install_task.cmd - автозапуск (крок 16)', 'install_task.cmd'),
                  ('А.3. ipon.txt', 'ipon.txt')]:
    d.h2(title)
    d.code(read(os.path.join(ROOT, fn)).rstrip('\n'), size=15, per_row=55)

# ---------------------------------------------------------------- docx assembly
if os.path.exists(BUILD):
    shutil.rmtree(BUILD)
with zipfile.ZipFile(TPL) as z:
    z.extractall(BUILD)
doc_xml = read(os.path.join(BUILD, 'word/document.xml'))
open(os.path.join(BUILD, 'word/document.xml'), 'w', encoding='utf8').write(d.render(doc_xml))
for f in ('footer2.xml', 'footer3.xml'):
    p = os.path.join(BUILD, 'word', f)
    s = read(p).replace('Піонтківський В. І.', 'Власенко О.').replace('Лр7', 'Лр2')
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
    for base, _, files in os.walk(BUILD):
        for f in files:
            full = os.path.join(base, f)
            arc = os.path.relpath(full, BUILD)
            if arc != '[Content_Types].xml':
                z.write(full, arc)
subprocess.run(['soffice', '--headless', '--convert-to', 'pdf', '--outdir', ROOT, OUT], check=True,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
print('done')
