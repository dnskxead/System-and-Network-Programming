# -*- coding: utf-8 -*-
"""Складає звіт ГрицайДенис_СМП_ЛР_5.docx на основі шаблону ЛР (рамка + штамп)."""
import csv, os, shutil, subprocess, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docxlib import Doc
from winapi_ref import API

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
GR = os.path.join(HERE, 'graphs')
SH = os.path.join(ROOT, 'screenshots')
TPL = '/home/denys/Навчання/3курс/1семестр/ЛМІ/ГрицайДенис_ЛР_7.docx'
OUT = os.path.join(ROOT, 'ГрицайДенис_СМП_ЛР_5.docx')
BUILD = '/tmp/claude-1000/report_build5'
REPO = 'https://github.com/dnskxead/System-and-Network-Programming'


def read(p):
    return open(p, encoding='utf8').read()


def log(name):
    return read(os.path.join(HERE, 'logs', name)).rstrip('\n')


# ---------- дані експериментів ----------
rows = list(csv.DictReader(open(os.path.join(HERE, 'logs', 'results.csv'), encoding='utf8')))
for r in rows:
    for k in r:
        if k != 'experiment':
            r[k] = float(r[k])


def sel(exp, **kw):
    return sorted([r for r in rows if r['experiment'] == exp and all(r[k] == v for k, v in kw.items())],
                  key=lambda r: [r[k] for k in ('threads', 'size', 'intensity', 'mem_mb', 'delay_ms')])


A = sel('A_threads')
tA = {int(r['threads']): r for r in A}
best = min(A, key=lambda r: r['time_ms'])
t1 = tA[1]['time_ms']
NCPU = 20
sp_best = t1 / best['time_ms']
B_sum = sel('B_size', mode=0); B_std = sel('B_size', mode=1); B_q = sel('B_size', mode=2)
C1 = sel('C_intens', threads=1); C8 = sel('C_intens', threads=8)
D = sorted(sel('D_memory'), key=lambda r: r['mem_mb'])
E1 = sorted(sel('E_delay', threads=1), key=lambda r: r['delay_ms']); E8 = sorted(sel('E_delay', threads=8), key=lambda r: r['delay_ms'])
F = {(int(r['sync']), int(r['threads'])): r for r in sel('F_sync')}
all_ok = all(r['ok'] == 1 for r in rows)


def shot(d, folder, f, cap, w=16.0):
    p = os.path.join(folder, f)
    if os.path.exists(p):
        d.image(p, w, cap)


d = Doc()
d.title('Лабораторна робота 5')
d.title('Тема № 5. Динамічно зв’язувані бібліотеки (DLL) в C/C++')
d.para('Мета: вивчити принципи роботи з динамічно зв’язуваними бібліотеками (DLL) у Windows, навчитися коректно завантажувати та відвантажувати бібліотеки під час роботи програми, '
       'будувати об’єктно-орієнтовану архітектуру з розділенням класів по DLL, працювати з API LoadLibrary, GetProcAddress, FreeLibrary, а також аналізувати використання системних ресурсів при багатопотокових обчисленнях.')
d.h1('Хід роботи')

# ------------------------------------------------------------ 0
d.h1('Завдання 0. Середовище, склад проєкту та репозиторій')
d.para('Проєкт складається з трьох модулів, що збираються окремо: Interface.dll, Compute.dll та MainApp.exe. Мова - C++14 з прямими викликами WinAPI; збирання - MinGW-w64 (x86_64-w64-mingw32-g++-posix, POSIX-потоки для std::thread), '
       'Makefile у корені проєкту. Запуск і вимірювання виконані під Wine 10 на Linux (процесор Intel Core i5-13500HX: 14 ядер / 20 логічних процесорів, 30 ГБ RAM): потоки виконуються як потоки Linux, ресурси процесу '
       'читаються тими самими функціями WinAPI (GetProcessMemoryInfo, GetProcessTimes, Toolhelp), тому графіки відображають поведінку програми, але абсолютні значення відрізняються від «рідної» Windows, особливо для менеджера пам’яті й планувальника. '
       'Графіки побудовані на Python + matplotlib з CSV-файлів, які створює сама програма (MainApp --benchmark, --timeline).')
d.code('Л.р.5/\n'
       '├── Interface/Interface.h, Interface.cpp   - Interface.dll: ICompute, фабрика CreateCompute, журнал\n'
       '├── Compute/Compute.cpp                    - Compute.dll: багатопотокова реалізація ICompute\n'
       '├── MainApp/MainApp.cpp                    - MainApp.exe: статичний імпорт Interface.dll, динамічний - Compute.dll, монітор ресурсів\n'
       '├── Makefile                               - збирання → bin/Interface.dll, bin/Compute.dll, bin/MainApp.exe\n'
       '├── bin/                                   - зібрані модулі та бібліотека імпорту libInterface.dll.a\n'
       '└── report/ (logs, graphs, build_report.py, plot_graphs.py), screenshots/', size=17)
d.para('Репозиторій (гілка lab5): ' + REPO + '/tree/lab5')

# ------------------------------------------------------------ 1 theory
d.h1('Завдання 1. Теоретичні відомості')
d.h2('1.1. Динамічно зв’язувані бібліотеки')
d.para('DLL (Dynamic Link Library) - файл із кодом і даними, який завантажується в адресний простір процесу під час виконання й може використовуватись багатьма програмами одночасно: сторінки коду розділяються між процесами, '
       'а дані (глобальні змінні) в кожному процесі свої. На відміну від статичної бібліотеки (.lib/.a), код якої копіюється у виконуваний файл при збиранні, DLL оновлюється окремо від програми, зменшує розмір EXE та економить пам’ять.')
d.table(['Спосіб підключення', 'Як працює', 'У цій роботі'], [
    ['Статичний імпорт (implicit linking)', 'EXE збирається з бібліотекою імпорту (.lib/.dll.a); таблиця імпорту EXE містить імена функцій DLL; завантажувач Windows сам завантажує DLL до виконання main; якщо DLL немає - програма не стартує', 'Interface.dll (CreateCompute, ComputeLog, InterfaceVersion)'],
    ['Динамічне завантаження (explicit linking)', 'програма сама викликає LoadLibraryW → GetProcAddress → FreeLibrary; DLL завантажується за потребою, її відсутність обробляється програмно', 'Compute.dll (за запитом, лише якщо ще не в пам’яті, відвантажується після обчислень)'],
], [2600, 4400, 2366], size=20)
d.h2('1.2. Експорт і імпорт, ABI C++ через межу DLL')
d.bullet('`__declspec(dllexport)` додає символ у таблицю експорту DLL; `__declspec(dllimport)` повідомляє компілятору, що символ - з DLL. Один заголовок обслуговує обидва боки через макрос INTERFACE_API.')
d.bullet('Імена C++-функцій компілятор «декорує» (name mangling), тому фабрики, що шукаються через GetProcAddress, оголошують `extern "C"` - експортується просте ім’я CreateCompute.')
d.bullet('Через межу модулів безпечно передавати **вказівник на абстрактний клас** (інтерфейс): викликається віртуальний метод через таблицю віртуальних функцій, код якого лежить у DLL. Створення об’єкта - фабрикою, знищення - методом Release() у тій самій DLL (щоб `new` і `delete` виконувались тим самим менеджером пам’яті).')
d.bullet('Не слід передавати через межу DLL об’єкти STL, які DLL повинна звільняти; у роботі `SetData(const std::vector<int>&)` приймає лише посилання на чужий вектор і копіює його у власний.')
d.h2('1.3. Життєвий цикл DLL')
d.para('LoadLibrary відображає файл у пам’ять, будує таблицю імпорту (завантажує залежності: Compute.dll залежить від Interface.dll), збільшує **лічильник посилань** і викликає DllMain(DLL_PROCESS_ATTACH). '
       'FreeLibrary зменшує лічильник і при нулі викликає DllMain(DLL_PROCESS_DETACH) та видаляє модуль з адресного простору. GetModuleHandle лише перевіряє наявність модуля, не збільшуючи лічильника.')
d.h2('1.4. Потоки та ресурси процесу')
d.para('Потік - одиниця планування, має власний стек (за замовчуванням 1 МБ віртуального адресного простору) і ділить пам’ять процесу з іншими потоками. Планувальник ОС розподіляє процесорний час між потоками за пріоритетами; '
       'якщо потоків більше за логічні процесори, вони виконуються по черзі (витрати на перемикання контексту), а надмірна кількість потоків збільшує споживання пам’яті (стеки) і час життєвого циклу. '
       'Ресурси процесу вимірюються: робочий набір (сторінки у фізичній пам’яті) і приватна пам’ять - GetProcessMemoryInfo; кількість потоків - Toolhelp32; навантаження CPU - прирости GetProcessTimes.')

# ------------------------------------------------------------ 2 arch
d.h1('Завдання 2. Архітектура програмного продукту')
d.table(['Модуль', 'Вміст', 'Як підключається'], [
    ['Interface.dll', 'абстрактний клас ICompute (SetData, Run, GetResult, GetVersion, Release + SetMode, SetIntensity, SetMemoryLoadMb, SetDelayMs, SetSyncMode, SetBlockSize, EnableLog, GetElapsedMs, GetThreadsUsed); фабрика CreateCompute (еталонна однопотокова реалізація ReferenceCompute); InterfaceVersion; спільний журнал ComputeLog / ComputeLogEnable', 'статично: MainApp.exe і Compute.dll збираються з libInterface.dll.a; Interface.dll завантажується разом із запуском'],
    ['Compute.dll', 'клас Compute : ICompute: багатопотоковий повний перебір (сума парних), сортування std::sort або qsort по частинах із паралельним злиттям; штучне навантаження пам’яті; обмеження кількості потоків; затримки sleep_for; три способи синхронізації; експорт CreateCompute та GetLiveObjects', 'динамічно: LoadLibraryW + GetProcAddress, відвантаження FreeLibrary'],
    ['MainApp.exe', 'сценарії --demo, --benchmark, --timeline, --check; монітор ресурсів (CreateThread); генерація даних; запис CSV', '-'],
], [1800, 5000, 2566], size=20)
d.label('Interface.h - інтерфейс')
d.code('class INTERFACE_API ICompute {\n'
       'public:\n'
       '  virtual void        SetData(const std::vector<int> &data) = 0;\n'
       '  virtual void        Run(int threadsCount) = 0;\n'
       '  virtual long long   GetResult() = 0;\n'
       '  virtual const char *GetVersion() = 0;\n'
       '  virtual void        Release() = 0;\n'
       '  /* розширення: SetMode, SetIntensity, SetMemoryLoadMb, SetDelayMs, SetSyncMode, SetBlockSize, EnableLog, GetElapsedMs, GetThreadsUsed */\n'
       '};\n'
       'extern "C" INTERFACE_API ICompute *CreateCompute();          /* фабрика в Interface.dll */\n'
       'typedef ICompute *(*CreateCompute_t)();                      /* для GetProcAddress */', size=17)
d.label('Динамічне підключення Compute.dll у MainApp.exe')
d.code('HMODULE hExisting = GetModuleHandleW(L"Compute.dll");        /* чи вже в пам’яті? */\n'
       'HMODULE hCompute = hExisting ? hExisting : LoadLibraryW(L"Compute.dll");\n'
       'bool bWeLoaded = (hExisting == NULL);                         /* відвантажуємо лише те, що завантажили самі */\n'
       'CreateCompute_t pfnCreate = (CreateCompute_t)GetProcAddress(hCompute, "CreateCompute");\n'
       'ICompute *pObj = pfnCreate();\n'
       'pObj->SetData(aData);  pObj->Run(8);  long long llRes = pObj->GetResult();\n'
       'pObj->Release();                                              /* спершу знищити об’єкт */\n'
       'if (bWeLoaded) FreeLibrary(hCompute);                         /* потім відвантажити DLL */\n'
       '/* GetModuleHandleW(L"Compute.dll") == NULL - DLL відвантажена */', size=16)

# ------------------------------------------------------------ 3 globals
d.h1('Завдання 3. Глобальні змінні, константи та структури')
d.table(['Ім’я', 'Тип / файл', 'Призначення'], [
    ['g_hCompute', 'static HMODULE, MainApp.cpp', 'дескриптор Compute.dll (NULL - не завантажена)'],
    ['g_bWeLoaded', 'static bool, MainApp.cpp', 'чи завантажили DLL ми (якщо ні - вона була в пам’яті, FreeLibrary не викликається)'],
    ['g_nCpu', 'static int, MainApp.cpp', 'кількість логічних процесорів (GetActiveProcessorCount)'],
    ['g_fCsv', 'static FILE*, MainApp.cpp', 'файл результатів експериментів'],
    ['g_bLogEnabled, g_mtxLog', 'static, Interface.cpp', 'прапорець та мютекс спільного журналу (запис із різних потоків)'],
    ['g_nLiveObjects', 'static std::atomic<int>, Compute.cpp', 'кількість живих об’єктів Compute (експорт GetLiveObjects)'],
    ['g_uSink', 'static std::atomic<unsigned>, Compute.cpp', '«приймач» штучних обчислень, щоб компілятор не відкинув їх як зайві'],
    ['ComputeMode: MODE_SUM_EVEN, MODE_STD_SORT, MODE_QSORT', 'enum, Interface.h', 'режими обчислень'],
    ['SyncMode: SYNC_LOCAL, SYNC_MUTEX, SYNC_ATOMIC', 'enum, Interface.h', 'способи накопичення результату'],
    ['SAMPLE, MONITOR, CONFIG, RESULT', 'struct, MainApp.cpp', 'знімок ресурсів; монітор (потік, вектор знімків); конфігурація експерименту; результат запуску'],
], [3300, 3000, 3066], size=20)
d.para('Іменування за угорською нотацією: префікси h (дескриптор), p/pfn (вказівник/вказівник на функцію), a (масив), n (ціле), ll (long long), d (double), sz (рядок), b (прапорець), u (unsigned), mtx (мютекс), g_ (глобальні), m_ (поля класу).')

# ------------------------------------------------------------ 4 methods
d.h1('Завдання 4. Методи та прийоми')
d.bullet('**Розділення на DLL через абстрактний інтерфейс.** EXE знає лише ICompute; реалізацій може бути кілька (еталонна в Interface.dll, багатопотокова в Compute.dll) - їх можна підміняти без перезбирання EXE.')
d.bullet('**Завантаження за запитом.** Перед LoadLibraryW виконується GetModuleHandleW; якщо DLL вже завантажена, використовується її дескриптор (без FreeLibrary). Після обчислень об’єкт знищується через Release(), далі FreeLibrary; GetModuleHandleW перевіряє, що DLL справді відвантажена.')
d.bullet('**Багатопотоковість.** Дані ділються на nThreads діапазонів; кожен потік обробляє блоками (за замовчуванням 4096 елементів). Для сортування - сортування діапазонів у потоках і парне паралельне злиття (std::inplace_merge). Кількість потоків обмежується параметром Run(n) (0 = кількість процесорів, максимум 4096, не більше за число елементів).')
d.bullet('**Штучне навантаження.** Пам’ять: SetMemoryLoadMb(N) виділяє N блоків по 1 МБ і торкається кожної сторінки (4 КБ), щоб вони потрапили в робочий набір. Процесор: SetIntensity(K) - K додаткових ітерацій лінійної конгруентної послідовності на кожен елемент. Затримка: SetDelayMs(T) - sleep_for(T мс) після кожного блоку.')
d.bullet('**Синхронізація.** SYNC_LOCAL - потік накопичує локальну суму й додає її в кінці; SYNC_MUTEX - кожен блок додається в загальну суму під std::mutex; SYNC_ATOMIC - через std::atomic<long long>. Розмір блоку (SetBlockSize) визначає частоту синхронізації.')
d.bullet('**Вимірювання ресурсів.** Окремий потік WinAPI (CreateThread) кожні 10 мс знімає: робочий набір і приватну пам’ять (GetProcessMemoryInfo), кількість потоків процесу (Toolhelp32), завантаження CPU (прирости GetProcessTimes). Для кожної конфігурації виконується 3 запуски, береться медіана часу.')
d.bullet('**Перевірка правильності.** Результат кожного запуску порівнюється з еталоном із Interface.dll (однопотокова реалізація): для суми - збіг суми, для сортувань - збіг контрольної суми Σ a[i]·(i mod 31 + 1) відсортованого масиву. ' + ('Усі виконані запуски дали правильний результат.' if all_ok else 'УВАГА: частина запусків не збіглась з еталоном.'))
d.bullet('**Стороння бібліотека.** Використано стандартну бібліотеку C++: <algorithm> (std::sort, std::inplace_merge), <thread>, <mutex>, <atomic>, <chrono>, а також бібліотеку Windows SDK Psapi (GetProcessMemoryInfo) і Toolhelp (tlhelp32.h).')

# ------------------------------------------------------------ 5 structure
d.h1('Завдання 5. Структура програми')
d.table(['Функція / клас', 'Файл', 'Призначення'], [
    ['ICompute', 'Interface.h', 'абстрактний інтерфейс обчислень'],
    ['ReferenceCompute, CreateCompute, InterfaceVersion, ComputeLog, ComputeLogEnable, DllMain', 'Interface.cpp', 'еталонна реалізація, фабрика, версія, журнал, точка входу DLL'],
    ['Compute::Run, RunSum, RunSort, SetData та Set*; CreateCompute, GetLiveObjects, DllMain, CompareInt', 'Compute.cpp', 'багатопотокова реалізація та експорт'],
    ['LoadComputeDll, UnloadComputeDll, IsComputeLoaded', 'MainApp.cpp', 'динамічне підключення Compute.dll (GetModuleHandleW, LoadLibraryW, GetProcAddress, FreeLibrary)'],
    ['MonitorProc, MonitorStart, MonitorStop, CountThreads, ProcessCpuMs', 'MainApp.cpp', 'монітор ресурсів'],
    ['RunDemo', 'MainApp.cpp', 'демонстрація життєвого циклу DLL і перевірка результатів'],
    ['RunOnce, RunMedian, Reference, Record, RunBenchmark', 'MainApp.cpp', 'експерименти A-F, еталон, запис CSV'],
    ['RunTimeline, MakeData, NowMs, main, Usage', 'MainApp.cpp', 'часова шкала; генерація даних; точка входу'],
], [4500, 1700, 3166], size=20)

# ------------------------------------------------------------ 6 api
d.h1('Завдання 6. Опис використаних функцій та засобів', pagebreak=True)
d.para('Розбір за шаблоном: тип значення, що повертається; його зміст; параметри; дія; особливості; для параметрів-констант - споріднені константи.')
for i, a in enumerate(API, 1):
    d.h2(f'6.{i}. {a["name"]}')
    d.label('Синтаксис')
    d.code(a['syntax'], size=17)
    d.para(f'**Тип значення, що повертається:** {a["ret"]}')
    d.para(f'**Що воно означає:** {a["meaning"]}')
    d.para('**Параметри:**')
    for n, t, m in a['params']:
        d.bullet(f'`{n}` ({t}) - {m}')
    d.para(f'**Що виконує:** {a["does"]}')
    d.para(f'**Особливості:** {a["notes"]}')
    for grp, items in a['consts']:
        d.para(f'**Константи ({grp}):**')
        for c, t in items:
            d.bullet(f'`{c}` - {t}')

# ------------------------------------------------------------ 7 demo
d.h1('Завдання 7. Демонстрація роботи з DLL', pagebreak=True)
d.para('Сценарій `MainApp --demo 4 5000000`: до завантаження GetModuleHandleW(Compute.dll) повертає NULL; еталон із Interface.dll; завантаження Compute.dll, створення об’єкта через фабрику, три режими обчислень із перевіркою збігу з еталоном, Release і FreeLibrary; після цього GetModuleHandleW знову NULL.')
d.code(log('demo.txt'), size=15, per_row=60)
shot(d, SH, '01_demo.png', 'Рис. 1. MainApp --demo: статичний Interface.dll, динамічне завантаження й відвантаження Compute.dll.')
d.label('Журнал compute.log (спільний журнал Interface.dll, у який пишуть Compute.dll та MainApp.exe)')
d.code(log('compute_log_sample.txt'), size=15, per_row=60)

# ------------------------------------------------------------ 8 analysis
d.h1('Завдання 8. Аналіз ресурсів: графіки та висновки', pagebreak=True)
d.para('Експерименти виконує `MainApp --benchmark` (повний лог - report/logs/benchmark_console.txt, дані - results.csv). Кожна конфігурація виконана 3 рази, наведено медіану. '
       f'Тестова машина: {NCPU} логічних процесорів; усі {len(rows)} запусків ' + ('пройшли перевірку правильності.' if all_ok else 'крім помилкових - див. CSV.'))

d.h2('8.1. Кількість потоків (експеримент A)')
d.para('Повний перебір 20 млн елементів, інтенсивність 30 ітерацій на елемент; потоків 1…1024.')
shot(d, GR, 'A1_time_speedup.png', 'Рис. 2. Час виконання та прискорення залежно від кількості потоків.', 16.4)
d.para(f'Один потік виконує обчислення за {t1:.0f} мс. Найкращий час - {best["time_ms"]:.0f} мс при {int(best["threads"])} потоках (прискорення ×{sp_best:.1f}, що менше за ідеальне: пам’ять, спільні кеші, SMT-потоки ділять ядра). '
       f'Подальше збільшення потоків понад кількість логічних процесорів ({NCPU}) не прискорює, а сповільнює: при 64 потоках - {tA[64]["time_ms"]:.0f} мс, при 256 - {tA[256]["time_ms"]:.0f} мс, при 1024 - {tA[1024]["time_ms"]:.0f} мс '
       f'(у {tA[1024]["time_ms"]/best["time_ms"]:.1f} раза гірше за оптимум; прискорення відносно одного потоку падає з ×{sp_best:.1f} до ×{t1/tA[1024]["time_ms"]:.1f}): час витрачається на створення потоків, їх стеки та перемикання контексту.')
shot(d, GR, 'A2_threads_cpu_mem.png', 'Рис. 3. Кількість потоків у процесі, завантаження CPU та робочий набір залежно від запитаної кількості потоків.', 16.4)
d.para(f'Завантаження CPU зростає майже лінійно з числом потоків до кількості процесорів (максимум {max(r["cpu_pct"] for r in A):.0f}% при {int(max(A, key=lambda r: r["cpu_pct"])["threads"])} потоках) і потім падає: при сотнях потоків значна частина часу йде на службові операції (створення потоків, планування, синхронізація приєднання), а не на корисні обчислення. '
       'Робочий набір майже не залежить від кількості потоків, оскільки стеки потоків резервуються віртуально й підкачуються лише при використанні. Кількість потоків у процесі (графік ліворуч) відстежується за знімками з періодом 10 мс: короткоживучі потоки можуть не потрапити в знімок, тому на малих тривалостях пік виглядає меншим за запитаний.')

d.h2('8.2. Розмір вхідних масивів (експеримент B)')
shot(d, GR, 'B_size.png', 'Рис. 4. Час виконання та використання пам’яті залежно від розміру масиву (8 потоків).', 16.4)
d.para(f'Час повного перебору росте приблизно лінійно з розміром: від {B_sum[0]["time_ms"]:.0f} мс (1 млн) до {B_sum[-1]["time_ms"]:.0f} мс (50 млн), тобто у {B_sum[-1]["time_ms"]/B_sum[0]["time_ms"]:.0f} разів при збільшенні розміру у 50 разів. '
       f'Сортування росте швидше за лінійне (n·log n та злиття): std::sort - від {B_std[0]["time_ms"]:.0f} до {B_std[-1]["time_ms"]:.0f} мс (20 млн), qsort - від {B_q[0]["time_ms"]:.0f} до {B_q[-1]["time_ms"]:.0f} мс; '
       f'на найбільшому розмірі qsort повільніший за std::sort у {B_q[-1]["time_ms"]/B_std[-1]["time_ms"]:.1f} раза через виклик порівняння за вказівником. '
       f'Піковий робочий набір пропорційний розміру: {B_sum[-1]["peak_ws_mb"]:.0f} МБ для 50 млн елементів (вхідний вектор у MainApp + копія в Compute.dll + копія для еталона), а в режимі сортування - ще й робоча копія.')

d.h2('8.3. Інтенсивність обчислень (експеримент C)')
shot(d, GR, 'C_intensity.png', 'Рис. 5. Вплив інтенсивності обчислень на час і завантаження CPU (1 і 8 потоків).', 16.4)
d.para(f'При малій інтенсивності обчислення упираються у швидкість пам’яті: 8 потоків дають мізерний виграш ({C1[0]["time_ms"]:.0f} мс на 1 потік проти {C8[0]["time_ms"]:.0f} мс на 8 при інтенсивності 0). '
       f'При великій інтенсивності (200 ітерацій на елемент) обчислення залежать від процесора й масштабуються краще: {C1[-1]["time_ms"]:.0f} мс на 1 потік проти {C8[-1]["time_ms"]:.0f} мс на 8 (прискорення ×{C1[-1]["time_ms"]/C8[-1]["time_ms"]:.1f}); '
       f'завантаження CPU для 8 потоків зростає з {C8[0]["cpu_pct"]:.0f}% до {C8[-1]["cpu_pct"]:.0f}%. Висновок: паралелізм ефективний для задач, що обмежені процесором, і малоефективний для задач, обмежених пам’яттю.')

d.h2('8.4. Штучне навантаження пам’яті (експеримент D)')
shot(d, GR, 'D_memory.png', 'Рис. 6. Пам’ять процесу та час виконання залежно від штучно виділеної пам’яті.', 16.4)
slope = (D[-1]['time_ms'] - D[0]['time_ms']) / D[-1]['mem_mb']
d.para(f'Робочий набір зростає пропорційно виділеній пам’яті: з {D[0]["peak_ws_mb"]:.0f} МБ без навантаження до {D[-1]["peak_ws_mb"]:.0f} МБ при {int(D[-1]["mem_mb"])} МБ (приріст {D[-1]["peak_ws_mb"]-D[0]["peak_ws_mb"]:.0f} МБ ≈ виділене). '
       f'Час запуску також зростає лінійно - з {D[0]["time_ms"]:.0f} до {D[-1]["time_ms"]:.0f} мс (≈ {slope:.2f} мс на кожен виділений МБ): у виміряний час входить виділення блоків і «торкання» кожної сторінки (обнулення сторінок ядром), а самі обчислення від обсягу виділеної пам’яті не залежать. '
       'Показник PrivateUsage у середовищі Wine не підтримується (завжди 0), тому на графіку наведено лише робочий набір. Доки вистачає фізичної пам’яті (30 ГБ), система не вдається до підкачки; '
       'при виході за її межі ОС почала б витісняти сторінки у файл підкачки, і час зріс би на порядки - це і є межа деградації за пам’яттю.')

d.h2('8.5. Затримки потоків (експеримент E)')
shot(d, GR, 'E_delay.png', 'Рис. 7. Вплив затримки sleep_for на блок на час виконання і завантаження CPU.', 16.4)
d.para(f'Затримка після кожного блоку моделює очікування (ввід-вивід, мережа): час виконання визначається в основному сном - 1 потік: {E1[0]["time_ms"]:.0f} мс без затримки і {E1[-1]["time_ms"]:.0f} мс при {int(E1[-1]["delay_ms"])} мс; '
       f'8 потоків спляють паралельно і виконуються у {E1[-1]["time_ms"]/E8[-1]["time_ms"]:.1f} раза швидше ({E8[-1]["time_ms"]:.0f} мс). Завантаження CPU при цьому падає ({E1[-1]["cpu_pct"]:.1f}% для 1 потоку): потік, що спить, не споживає процесорного часу - планувальник віддає його іншим потокам. '
       'Отже, для задач з очікуванням потоків можна створювати більше, ніж процесорів, а для чисто обчислювальних - ні.')

d.h2('8.6. Синхронізація потоків (експеримент F)')
shot(d, GR, 'F_sync.png', 'Рис. 8. Накопичення результату: локально, під mutex та через atomic (дрібні блоки по 16 елементів).', 16.4)
d.para(f'При накопиченні кожного блоку (16 елементів) у загальну змінну потоки конкурують за неї. Для 8 потоків час: локально {F[(0,8)]["time_ms"]:.0f} мс, atomic {F[(2,8)]["time_ms"]:.0f} мс, mutex {F[(1,8)]["time_ms"]:.0f} мс; '
       f'для 32 потоків: {F[(0,32)]["time_ms"]:.0f}, {F[(2,32)]["time_ms"]:.0f} і {F[(1,32)]["time_ms"]:.0f} мс. Тобто спільний ресурс під блокуванням (mutex) призводить до {F[(1,32)]["time_ms"]/F[(0,32)]["time_ms"]:.1f}-кратного уповільнення відносно варіанта без синхронізації, '
       f'а додавання потоків в таких умовах не прискорює, а може погіршувати результат (для mutex: 1 потік - {F[(1,1)]["time_ms"]:.0f} мс, 32 потоки - {F[(1,32)]["time_ms"]:.0f} мс). Найкраща практика - локальні накопичувачі та одна синхронізація в кінці.')

d.h2('8.7. Часові шкали одного запуску')
shot(d, GR, 'T1_timeline_8.png', 'Рис. 9. Пам’ять, потоки та CPU в часі: 8 потоків, 20 млн елементів.', 16.6)
shot(d, GR, 'T2_timeline_64_mem.png', 'Рис. 10. Те саме при 64 потоках і штучному навантаженні пам’яті 1024 МБ.', 16.6)
d.para('На часових шкалах видно фази: початок (лише головний потік і монітор), виділення пам’яті (стрибок робочого набору), обчислення (зростання кількості потоків і завантаження CPU) і завершення (потоки зникають, CPU падає до нуля; пам’ять звільняється після Release). '
       'При 64 потоках фаза створення потоків помітна на графіку, а пам’ять після звільнення повертається до початкового рівня - DLL не «тримає» зайвих ресурсів.')

d.h2('8.8. Загальні висновки аналізу')
d.bullet(f'**Коли система починає деградувати.** Оптимум - близько кількості логічних процесорів ({int(best["threads"])} потоків при {NCPU} процесорах). Далі продуктивність падає: при 1024 потоках час у {tA[1024]["time_ms"]/best["time_ms"]:.1f} раза гірший. За пам’яттю деградація настає не при збільшенні потоків (стеки віртуальні), а при виході обсягу даних за фізичну пам’ять.')
d.bullet('**Як ОС розподіляє ресурси.** Планувальник розкидає потоки по логічних процесорах; при кількості потоків понад процесорів вони витісняють один одного (перемикання контексту), потоки, що сплять, не споживають CPU. Пам’ять виділяється сторінками «на вимогу»: робочий набір зростає лише для сторінок, до яких торкнулися (проявилось у експерименті D).')
d.bullet('**Як поводиться DLL.** Compute.dll завантажується за запитом (LoadLibraryW), не завантажується повторно, якщо вже в пам’яті (GetModuleHandleW), після Release і FreeLibrary модуль зникає з адресного простору; різні навантаження (потоки, обсяг, інтенсивність) не змінюють інтерфейс - EXE працює з ICompute однаково. Дані й потоки належать процесу, а не DLL, тому всі ресурси враховуються в одному процесі.')
d.bullet('**Практичні рекомендації.** Кількість потоків для обчислень ≈ кількості логічних процесорів; для задач з очікуванням - більше; на спільних даних - локальні накопичувачі замість mutex; між DLL передавати інтерфейси, а не об’єкти STL.')

d.h1('Висновки')
d.para('Розроблено проєкт із трьох модулів: Interface.dll (абстрактний інтерфейс ICompute, фабрика, журнал), Compute.dll (багатопотокова реалізація: повний перебір, std::sort/qsort, штучне навантаження пам’яті, обмеження потоків) та MainApp.exe '
       '(статичний імпорт Interface.dll, динамічне підключення Compute.dll через GetModuleHandleW, LoadLibraryW, GetProcAddress, FreeLibrary). Використано сторонні бібліотеки (<algorithm>, <thread>, <chrono>, Psapi, Toolhelp). '
       'Виміряно й проаналізовано використання пам’яті, кількість потоків, час виконання та завантаження CPU при варіюванні потоків, розміру даних, інтенсивності, пам’яті, затримок і способів синхронізації; побудовано графіки та сформульовано висновки про деградацію системи, розподіл ресурсів ОС і поведінку DLL.')
d.para('Посилання на роботу - ' + REPO + '/tree/lab5')

# ------------------------------------------------------------ appendix
d.h1('Додаток А. Тексти програм', pagebreak=True)
files = [('Interface/Interface.h', 'Interface.h'), ('Interface/Interface.cpp', 'Interface.cpp'), ('Interface/ConsoleOut.h', 'ConsoleOut.h'), ('Compute/Compute.cpp', 'Compute.cpp'),
         ('MainApp/MainApp.cpp', 'MainApp.cpp'), ('Makefile', 'Makefile'), ('report/plot_graphs.py', 'plot_graphs.py (побудова графіків)')]
for n, (rel, title) in enumerate(files, 1):
    d.h2(f'А.{n}. {title}')
    d.code(read(os.path.join(ROOT, rel)).rstrip('\n'), size=15, per_row=55)

# ------------------------------------------------------------ assembly
if os.path.exists(BUILD):
    shutil.rmtree(BUILD)
with zipfile.ZipFile(TPL) as z:
    z.extractall(BUILD)
doc_xml = read(os.path.join(BUILD, 'word/document.xml'))
open(os.path.join(BUILD, 'word/document.xml'), 'w', encoding='utf8').write(d.render(doc_xml))
for f in ('footer2.xml', 'footer3.xml'):
    p = os.path.join(BUILD, 'word', f)
    open(p, 'w', encoding='utf8').write(read(p).replace('Піонтківський В. І.', 'Власенко О.').replace('Лр7', 'Лр5'))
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
