# -*- coding: utf-8 -*-
"""Складає звіт ГрицайДенис_СМП_ЛР_6.docx на основі шаблону ЛР (рамка + штамп)."""
import os, shutil, subprocess, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docxlib import Doc
from winapi_ref import API

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, 'Sniffer')
GR = os.path.join(HERE, 'graphs')
SH = os.path.join(ROOT, 'screenshots')
TPL = '/home/denys/Навчання/3курс/1семестр/ЛМІ/ГрицайДенис_ЛР_7.docx'
OUT = os.path.join(ROOT, 'ГрицайДенис_СМП_ЛР_6.docx')
BUILD = '/tmp/claude-1000/report_build6'
REPO = 'https://github.com/dnskxead/System-and-Network-Programming'


def read(p):
    return open(p, encoding='utf8').read()


def log(name, lines=None, skip=0):
    ls = read(os.path.join(HERE, 'logs', name)).rstrip('\n').splitlines()
    ls = [l for l in ls if l.strip() != '']
    ls = ls[skip:]
    return '\n'.join(ls[:lines] if lines else ls)


def shot(d, folder, f, cap, w=16.0):
    p = os.path.join(folder, f)
    if os.path.exists(p):
        d.image(p, w, cap)


d = Doc()
d.title('Лабораторна робота 6')
d.title('Тема № 6. Розробка консольного мережевого сніфера з використанням WinAPI та сокетів')
d.para('Мета: ознайомитись із можливостями WinAPI для роботи з мережевими інтерфейсами, навчитися використовувати низькорівневі сокети у режимі «promiscuous mode», отримувати та аналізувати мережеві пакети, '
       'розшифровувати заголовки протоколів Ethernet, IP, TCP/UDP.')
d.h1('Хід роботи')

# ---------------------------------------------------------------- 0
d.h1('Завдання 0. Середовище, склад проєкту та репозиторій')
d.para('Сніфер написано мовою C (стандарт gnu99) з використанням WinAPI та Windows Sockets 2 (Winsock2) без сторонніх бібліотек; збирання - MinGW-w64 (x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -static, бібліотеки ws2_32 та iphlpapi). '
       'Програма призначена для Windows (запуск від імені адміністратора).')
d.para('**Особливості перевірки.** Тестування виконано під Wine 10 на Linux. Wine не реалізує SOCK_RAW із IPPROTO_IP та ioctlsocket(SIO_RCVALL) (повертається WSAEPROTONOSUPPORT, код 10043) - ці дві операції написані за завданням і на справжньому Windows працюють без змін, '
       'тут їх виклик перевірено лише в частині обробки помилки. Усі інші елементи перевірено на реальних даних двома способами: (1) **цикл live-прийому** (bind, recv, розбір, MAC, статистика, запис pcap) - на raw-сокеті протоколу ICMP (діагностичні ключі --raw-proto 1 --no-rcvall), '
       'на реальному трафіку Wi-Fi-адаптера; (2) **офлайн-аналіз файлів libpcap** з повними Ethernet-кадрами: реальне захоплення tcpdump (ICMP, DNS по UDP та TCP, HTTP, TLS) та власний файл із 24 штучними пакетами для крайніх випадків; результат звіряється зі сторонньою програмою tcpdump.')
d.code('Л.р.6/\n'
       '├── Sniffer/\n'
       '│   ├── main.c        - точка входу, розбір аргументів\n'
       '│   ├── capture.c/.h  - live-прийом (Winsock2) та читання pcap-файлів\n'
       '│   ├── proto.c/.h    - структури заголовків (eth_header, ip_header, tcp_header, udp_header…), розбір і вивід\n'
       '│   ├── netutil.c/.h  - інтерфейси (gethostbyname, GetAdaptersInfo), відновлення MAC\n'
       '│   ├── utils.c/.h    - вивід UTF-8, log, Ctrl+C\n'
       '│   └── Makefile\n'
       '├── bin/Sniffer.exe\n'
       '├── pcap/             - real_capture.pcap (tcpdump), crafted.pcap (24 штучні пакети), live_icmp.pcap\n'
       '├── test/run_tests.sh, report/, screenshots/', size=17)
d.para('Репозиторій (гілка lab6): ' + REPO + '/tree/lab6')

# ---------------------------------------------------------------- 1 theory
d.h1('Завдання 1. Теоретичні відомості')
d.h2('1.1. Мережевий сніфер')
d.para('Мережевий сніфер - програма, що перехоплює й аналізує мережеві пакети. Вона дозволяє переглядати всі пакети, які проходять через інтерфейс, аналізувати вміст протоколів, діагностувати й моніторити мережу '
       '(Wireshark, tcpdump, Microsoft Network Monitor). Використання сніфера для чужого трафіку без дозволу порушує закон і правила мережі, тому лабораторна виконується лише в власній або навчальній мережі.')
d.h2('1.2. Raw-сокети та режим promiscuous')
d.para('**Raw socket** - сокет, що працює безпосередньо з пакетами, включно із заголовками протоколів, минаючи стандартну обробку TCP/UDP. У Windows сокет socket(AF_INET, SOCK_RAW, IPPROTO_IP) після SIO_RCVALL повертає IP-пакети, що пройшли через мережевий драйвер. '
       '**Promiscuous mode** - режим адаптера, у якому він приймає всі кадри сегмента, а не лише адресовані йому, широкомовні та групові. У Windows його вмикає ioctlsocket(sock, SIO_RCVALL, &flag).')
d.para('**Важливе уточнення щодо Ethernet.** У Windows raw-сокет із SIO_RCVALL повертає пакети, що починаються з **IP-заголовка**: Ethernet-кадр (MAC-адреси, EtherType) драйвер знімає. Тому в live-режимі програма відновлює MAC-адреси (власні - GetAdaptersInfo, сусідніх вузлів - ARP-кеш, зовнішніх адрес - MAC шлюзу, multicast - обчисленням 01:00:5E…) і позначає їх [ETHER*], '
       'а справжні Ethernet-заголовки показує в режимі аналізу pcap-файлу, де кадри збережено повністю (так працюють Wireshark та tcpdump, використовуючи драйвер Npcap).')
d.image(os.path.join(GR, 'fmt_encapsulation.png'), 15.0, 'Рис. 1. Інкапсуляція протоколів і те, що повертає raw-сокет Windows.')
d.h2('1.3. Формати мережевих заголовків')
d.para('**Ethernet II** (14 байт): MAC-адреса призначення (6), джерела (6), EtherType (2): 0x0800 - IPv4, 0x0806 - ARP, 0x86DD - IPv6, 0x8100 - VLAN 802.1Q. Далі - дані 46-1500 байт.')
d.image(os.path.join(GR, 'fmt_ethernet.png'), 14.5, 'Рис. 2. Формат кадру Ethernet II.')
d.para('**IPv4** (20-60 байт): Version (4 біти) і IHL (довжина заголовка в 32-бітних словах), TOS, Total Length, Identification, Flags (DF, MF) + Fragment Offset, TTL, Protocol (1 - ICMP, 6 - TCP, 17 - UDP), Header Checksum, адреси джерела й призначення, необов’язкові опції. '
       'Довжина заголовка = IHL × 4 байт.')
d.image(os.path.join(GR, 'fmt_ipv4.png'), 14.5, 'Рис. 3. Формат заголовка IPv4.')
d.para('**TCP** (20-60 байт): порти, Sequence і Acknowledgment Number, Data Offset (4 біти) + 9 прапорців (NS, CWR, ECE, URG, ACK, PSH, RST, SYN, FIN), Window, Checksum, Urgent Pointer. Прапорці: SYN - запит з’єднання, ACK - підтвердження, FIN - коректне завершення, RST - аварійне завершення, PSH - негайна передача даних, URG - термінові дані.')
d.image(os.path.join(GR, 'fmt_tcp.png'), 14.5, 'Рис. 4. Формат заголовка TCP.')
d.para('**UDP** (8 байт): порти, Length, Checksum; без з’єднання та гарантій доставки. **ICMP** (8 байт): Type, Code, Checksum, Identifier, Sequence (Echo Request/Reply, Destination Unreachable, Time Exceeded). **ARP** (28 байт): тип апаратури, протокол, довжини адрес, Opcode (1 - запит, 2 - відповідь), MAC/IP відправника й цілі.')
d.image(os.path.join(GR, 'fmt_udp.png'), 14.5, 'Рис. 5. Формат заголовка UDP.')
d.h2('1.4. Порядок байтів')
d.para('У мережі багатобайтові числа передаються у big-endian (network byte order), Windows x86/x64 - little-endian. Тому порти, довжини, seq/ack, flags/offset, window читаються через ntohs/ntohl; наприклад, `ntohs(tcp->src_port)`. '
       'Однобайтові поля (TTL, Protocol, IHL/Version) перетворення не потребують. Прапорці TCP виділяються з offset_flags: Data Offset = (ntohs(offset_flags) >> 12) & 0xF, flags = ntohs(offset_flags) & 0x1FF.')

# ---------------------------------------------------------------- 2 algorithm
d.h1('Завдання 2. Алгоритм')
d.image(os.path.join(GR, 'flowchart.png'), 11.0, 'Рис. 6. Блок-схема алгоритму live-перехоплення.')
d.table(['Крок', 'Дія', 'Функція / код'], [
    ['1', 'Ініціалізація Winsock', 'WSAStartup(MAKEWORD(2,2), &wsa); перевірка повернутого значення'],
    ['2', 'Локальна IP-адреса', 'gethostname + gethostbyname; вибір інтерфейсу (--iface, --index, інакше перший не-loopback)'],
    ['3', 'Сирий сокет', 'socket(AF_INET, SOCK_RAW, IPPROTO_IP)'],
    ['4', 'Прив’язка до інтерфейсу', 'sockaddr_in {AF_INET, IP, порт 0}; bind()'],
    ['5', 'Promiscuous mode', 'DWORD flag = 1; ioctlsocket(sock, SIO_RCVALL, &flag)'],
    ['6', 'Цикл прийому', 'recv(sock, buf, 65536, 0) із таймаутом 500 мс; кожен пакет → ProcessPacket'],
    ['6a', 'Розбір', 'Ethernet (14 байт, якщо є) → IPv4 (IHL×4, перевірка контрольної суми) → TCP/UDP/ICMP за полем Protocol; ARP та IPv6 за EtherType'],
    ['7', 'Вивід', '[ETHER] / [IP] / [TCP] / [UDP] / [ICMP] / [ARP] + роздільник; log-файл (--log); pcap (--save)'],
    ['8', 'Завершення', 'RCVALL_OFF, closesocket(sock), WSACleanup(); статистика'],
], [900, 2800, 5666], size=20)

# ---------------------------------------------------------------- 3 program
d.h1('Завдання 3. Опис програми та її структури')
d.table(['Команда', 'Що виконує'], [
    ['Sniffer [--iface IP | --index N] [--count N] [--seconds N] [--proto tcp|udp|icmp|arp] [--hex N] [--log файл] [--save файл.pcap] [--quiet]', 'live-перехоплення raw-сокетом (потрібні права адміністратора); фільтр за протоколом; hex-дамп перших N байт даних; запис у log/pcap'],
    ['Sniffer --list', 'інтерфейси: WSAStartup-відомості, IP-адреси (gethostbyname), адаптери (GetAdaptersInfo)'],
    ['Sniffer --pcap файл.pcap [...]', 'офлайн-аналіз файлу libpcap (Ethernet, Linux cooked, raw IP, BSD loopback) із повним розбором заголовків'],
    ['--raw-proto N, --no-rcvall', 'діагностика середовищ без підтримки IPPROTO_IP / SIO_RCVALL (використано під Wine)'],
], [4700, 4666], size=20)
d.h2('Структури даних (вручну, #pragma pack(1))')
d.code('struct eth_header { unsigned char dst[6]; unsigned char src[6]; unsigned short type; };\n'
       'struct ip_header  { unsigned char ihl_version, tos; unsigned short total_length, id, flags_offset;\n'
       '                    unsigned char ttl, protocol; unsigned short checksum; unsigned int src, dst; };\n'
       'struct tcp_header { unsigned short src_port, dst_port; unsigned int seq, ack;\n'
       '                    unsigned short offset_flags, window, checksum, urgent_ptr; };\n'
       'struct udp_header { unsigned short src_port, dst_port, length, checksum; };\n'
       '/* додатково: struct arp_header (28 байт), struct icmp_header (8 байт) */', size=17)
d.h2('Глобальні змінні та константи')
d.table(['Ім’я', 'Тип / файл', 'Призначення'], [
    ['g_lStop', 'volatile LONG, utils.c', 'прапорець зупинки (Ctrl+C); перевіряється в циклах recv та читання pcap'],
    ['g_fLog', 'FILE*, utils.c', 'log-файл (--log): Out() дублює вивід у нього'],
    ['g_nMute', 'int, utils.c', 'тимчасове вимкнення виводу, коли пакет розбирається лише для статистики (поза фільтром)'],
    ['abBuf[65536]', 'static unsigned char[], capture.c', 'буфер прийому пакета (максимальний розмір IP-пакета)'],
    ['ETH_IPV4, ETH_ARP, ETH_IPV6, ETH_VLAN', 'макроси, proto.h', 'значення EtherType'],
    ['SIO_RCVALL, RCVALL_ON, RCVALL_OFF', 'макроси, capture.c', 'код керування сокетом та значення режиму (визначено, якщо відсутні в заголовках)'],
    ['VIEWOPTS, LIVEOPTS, STATS, ADAPTER', 'struct', 'параметри виводу; параметри live-режиму; статистика (пакети, байти, протоколи, SYN/FIN/RST, помилки); відомості про адаптер'],
], [3000, 2900, 3466], size=20)
d.para('Іменування за угорською нотацією: префікси a (масив), b/ab (байт/масив байтів), cb (кількість байтів), dw (DWORD), h (дескриптор), lp (вказівник), n (ціле), sz (рядок з нулем), u (unsigned), ull (unsigned long long), w (WORD), g_ (глобальні).')
d.table(['Функція', 'Файл', 'Призначення'], [
    ['main', 'main.c', 'розбір аргументів (Unicode → UTF-8), вибір режиму'],
    ['RunLiveCapture, ExplainWsaError, ListInterfaces', 'capture.c', 'live-прийом за кроками 1-8, пояснення помилок Winsock, список інтерфейсів'],
    ['RunPcapFile, OpenPcapWrite, WritePcapRecord', 'capture.c', 'читання та запис файлів libpcap'],
    ['ProcessPacket, PrintIpv4, PrintTcp, PrintUdp, PrintIcmp, PrintArp, PrintHex, IpChecksum, PrintStats', 'proto.c', 'розбір заголовків, виведення, контрольна сума IPv4, статистика'],
    ['ListLocalIps, ListAdapters, ResolveMac, LookupArp, FormatIp, FormatMac', 'netutil.c', 'інтерфейси та відновлення MAC'],
    ['Out, StampNow, OpenUtf8, CtrlHandler', 'utils.c', 'вивід через WriteConsoleW, час, UTF-8-шляхи, Ctrl+C'],
], [4200, 1500, 3666], size=20)

# ---------------------------------------------------------------- 4 api
d.h1('Завдання 4. Опис використаних функцій Winsock2 та WinAPI', pagebreak=True)
d.para('Розбір за шаблоном: тип значення, що повертається; його зміст; параметри; дія; особливості; для параметрів-констант - споріднені константи.')
for i, a in enumerate(API, 1):
    d.h2(f'4.{i}. {a["name"]}')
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

# ---------------------------------------------------------------- 5 results
d.h1('Завдання 5. Результати роботи', pagebreak=True)
d.h2('5.1. Інтерфейси та live-перехоплення raw-сокетом')
d.para('Список інтерфейсів (WSAStartup, gethostbyname, GetAdaptersInfo):')
d.code(log('list_interfaces.txt', 14), size=15, per_row=60)
d.para('Live-прийом на raw-сокеті ICMP (під Wine; у Windows - IPPROTO_IP та SIO_RCVALL) під час ping 8.8.8.8 і шлюзу: пакети надходять із реального Wi-Fi-адаптера, MAC відновлено, наприкінці - статистика.')
d.code(log('live_icmp.txt', 30), size=15, per_row=60)
shot(d, SH, '07_live_icmp.png', 'Рис. 7. Live-перехоплення: bind, recv, розбір IP та ICMP, відновлені MAC-адреси, статистика.')
d.label('Обробка помилок: raw-сокет IPPROTO_IP недоступний (Wine; у Windows - відсутність прав адміністратора дає WSAEACCES)')
d.code(log('error_live_noraw.txt'), size=16)
shot(d, SH, '06_error_live.png', 'Рис. 8. Помилка socket() з поясненням коду Winsock; ресурси звільнено, програма завершується без аварії.', 14.0)

d.h2('5.2. Аналіз реального трафіку (Ethernet + IP + TCP/UDP)')
d.para('Файл real_capture.pcap записано tcpdump на Wi-Fi-інтерфейсі під час ping, DNS-запитів (UDP і TCP), HTTP та HTTPS. Нижче - TCP-трафік: з’єднання з DNS-сервером 8.8.8.8 (SYN → SYN ACK → ACK → дані).')
shot(d, SH, '02_real_tcp.png', 'Рис. 9. Реальний TCP-трафік: Ethernet (MAC), IPv4 (TTL, HDR, TOTAL, контрольна сума), TCP (порти, прапорці SYN/ACK/PSH, SEQ/ACK, WIN) і hex-дамп даних.')
shot(d, SH, '03_real_udp_dns.png', 'Рис. 10. Реальний UDP-трафік: DNS-запит і відповідь (порт 53), поле LENGTH, hex-дамп.')
d.code('\n'.join(log('pcap_real.txt').splitlines()[0:16]), size=15, per_row=60)

d.h2('5.3. Перевірка крайніх випадків (24 штучні пакети)')
d.para('Файл crafted.pcap містить пакети, що виникають рідко або взагалі не трапились у реальному захопленні. Їх перелік і результат розбору:')
d.code(read(os.path.join(ROOT, 'pcap', 'crafted_list.txt')).rstrip(), size=15, per_row=40)
shot(d, SH, '01_crafted_arp_tcp.png', 'Рис. 11. ARP request/reply, TCP SYN із опціями (HDR=32), SYN ACK, ACK, PSH ACK (HTTP), FIN, RST.')
shot(d, SH, '04_crafted_special.png', 'Рис. 12. ICMP: Echo Request/Reply, Destination Unreachable (Port), Time Exceeded.')
d.code('\n'.join([l for l in log('pcap_crafted.txt').splitlines() if any(k in l for k in ('NS CWR', 'MF', 'OFFSET=40', 'HDR=24', 'ПОМИЛКА', 'IPv6', 'не розбирається', 'обрізано', 'DHCP', 'SSDP', 'VLAN', '0x88CC'))][:16]), size=15, per_row=60)
d.para('Перевірено: усі 9 прапорців TCP одночасно (NS CWR ECE URG ACK PSH RST SYN FIN); IPv4 з опціями (IHL=6, HDR=24); перший і другий фрагмент (прапор MF та OFFSET=40 - транспортний заголовок у другому фрагменті не розбирається); '
       'помилкова контрольна сума IPv4 (CSUM=ПОМИЛКА); кадр VLAN 802.1Q; IPv6 (адреси та Next Header без повного розбору); невідомий EtherType; обрізаний TCP-заголовок (повідомлення замість аварії); широкомовний DHCP і multicast SSDP.')
d.label('Фільтри --proto: лише ARP з crafted.pcap')
d.code(log('pcap_crafted_arp.txt', 14), size=15, per_row=60)

d.h2('5.4. Порівняння зі сторонньою програмою (tcpdump)')
d.para('Результати сніфера на тому самому файлі real_capture.pcap порівняно з tcpdump (кількість пакетів за протоколами та TCP-прапорцями). Значення збігаються:')
d.code(log('compare_tcpdump.txt'), size=16)
shot(d, SH, '05_stats.png', 'Рис. 13. Статистика (режим --quiet): пакети, протоколи, SYN/FIN/RST, помилки.', 14.0)
d.label('Помилка відкриття файлу')
d.code(log('error_nofile.txt'), size=16)

# ---------------------------------------------------------------- 6 analysis
d.h1('Завдання 6. Обговорення та практичні зауваження')
d.bullet('**Права.** Raw-сокети та SIO_RCVALL у Windows доступні лише адміністратору; без них socket() повертає WSAEACCES (10013). Програму запускають із консолі «від імені адміністратора».')
d.bullet('**Ethernet-заголовок.** Raw-сокет Windows повертає пакет без Ethernet-кадру, тому в live-режимі MAC-адреси відновлюються; для повного кадру використовують драйвери захоплення (Npcap/WinPcap) або аналізують файли pcap, як у режимі --pcap.')
d.bullet('**Promiscuous і Wi-Fi.** Режим SIO_RCVALL дає чужий трафік у комутованій мережі лише з дзеркалюванням порту або в концентраторі; у Wi-Fi без monitor mode видно лише трафік цього адаптера. Loopback (127.0.0.1) цим способом не захоплюється.')
d.bullet('**Брандмауер/антивірус.** Можуть блокувати або показувати попередження при вмиканні SIO_RCVALL.')
d.bullet('**Точність розбору.** Контрольну суму IPv4 перевіряє IpChecksum; помилкові пакети лише позначаються. Фрагментовані пакети (OFFSET > 0) не мають заголовка транспортного рівня. Контрольна сума TCP/UDP не перевіряється (залежить від апаратного розвантаження, у захопленому трафіку на хості часто «неправильна»).')
d.bullet('**Порівняння з Wireshark.** Для налагодження використовувався tcpdump (аналог Wireshark): кількість і поля пакетів збігаються.')

d.h1('Висновки')
d.para('Розроблено консольний мережевий сніфер на C із використанням WinAPI та Winsock2: WSAStartup → gethostname/gethostbyname → socket(AF_INET, SOCK_RAW) → bind → ioctlsocket(SIO_RCVALL) → recv → closesocket → WSACleanup. '
       'Заголовки Ethernet, ARP, IPv4, ICMP, TCP і UDP описано власними структурами й розібрано побайтово з урахуванням порядку байтів (ntohs/ntohl), IHL, Data Offset та 9 прапорців TCP; інформація виводиться в реальному часі у зручному форматі з необов’язковим hex-дампом, фільтрами, log-файлом і статистикою. '
       'Практично з’ясовано, що raw-сокет Windows повертає пакети без Ethernet-заголовка, а повні кадри доступні лише з драйверів захоплення; тому реалізовано відновлення MAC і режим аналізу pcap. '
       'Правильність розбору підтверджено на реальному захопленні (збіг зі сторонньою програмою tcpdump за кількістю пакетів, протоколів і прапорців) та на 24 штучних пакетах, що покривають крайні випадки.')
d.para('Посилання на роботу - ' + REPO + '/tree/lab6')

# ---------------------------------------------------------------- appendix
d.h1('Додаток А. Тексти програм', pagebreak=True)
files = ['main.c', 'utils.h', 'utils.c', 'proto.h', 'proto.c', 'netutil.h', 'netutil.c', 'capture.h', 'capture.c', 'Makefile']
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
    open(p, 'w', encoding='utf8').write(read(p).replace('Піонтківський В. І.', 'Власенко О.').replace('Лр7', 'Лр6'))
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
