# -*- coding: utf-8 -*-
"""Схеми форматів пакетів і алгоритму (matplotlib)."""
import os
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'graphs')
os.makedirs(OUT, exist_ok=True)
plt.rcParams.update({'font.size': 9})
COL = ['#dbe9f6', '#e2f0d9', '#fff2cc', '#fbe5d6', '#e4dfec', '#d9eaea']


def header(fname, title, rows, width=32, unit=1.0):
    """rows: список рядків; кожен рядок - список (назва, біти, колір-індекс)."""
    h = len(rows) * 0.9 + 1.6
    fig, ax = plt.subplots(figsize=(10, h))
    ax.set_xlim(-0.5, width + 0.5)
    ax.set_ylim(-len(rows) - 0.3, 1.6)
    ax.axis('off')
    ax.text(width / 2, 1.15, title, ha='center', fontsize=11, weight='bold')
    for b in range(0, width, 4):
        ax.text(b + 0.5, 0.55, str(b), ha='center', fontsize=7, color='gray')
    ax.text(width - 0.5, 0.55, str(width - 1), ha='center', fontsize=7, color='gray')
    for r, row in enumerate(rows):
        x = 0
        for name, bits, ci in row:
            ax.add_patch(Rectangle((x, -r - 0.9), bits, 0.9, facecolor=COL[ci % len(COL)], edgecolor='black', lw=1))
            ax.text(x + bits / 2, -r - 0.45, name + ('\n(%d біт)' % bits if bits < 32 or True else ''), ha='center', va='center', fontsize=8)
            x += bits
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, fname), dpi=130)
    plt.close(fig)


header('fmt_ethernet.png', 'Кадр Ethernet II (байти)', [
    [('Destination MAC\n6 байт (48 біт)', 16, 0), ('Destination MAC\n(продовження)', 16, 0)],
    [('Destination MAC (кінець)', 8, 0), ('Source MAC\n6 байт', 24, 1)],
    [('Source MAC (кінець)', 16, 1), ('EtherType\n2 байти', 16, 2)],
    [('Payload (дані, 46-1500 байт): IPv4 (0x0800), ARP (0x0806), IPv6 (0x86DD)', 32, 3)],
], 32)
header('fmt_ipv4.png', 'Заголовок IPv4', [
    [('Version', 4, 0), ('IHL', 4, 0), ('TOS', 8, 1), ('Total Length', 16, 2)],
    [('Identification', 16, 3), ('Flags', 3, 4), ('Fragment Offset', 13, 4)],
    [('TTL', 8, 0), ('Protocol', 8, 1), ('Header Checksum', 16, 2)],
    [('Source IP Address', 32, 3)],
    [('Destination IP Address', 32, 4)],
    [('Options (0-40 байт) + Padding, якщо IHL > 5', 32, 5)],
], 32)
header('fmt_tcp.png', 'Заголовок TCP', [
    [('Source Port', 16, 0), ('Destination Port', 16, 1)],
    [('Sequence Number', 32, 2)],
    [('Acknowledgment Number', 32, 3)],
    [('Data Offset', 4, 0), ('Reserved', 3, 5), ('NS CWR ECE URG ACK PSH RST SYN FIN', 9, 4), ('Window Size', 16, 1)],
    [('Checksum', 16, 2), ('Urgent Pointer', 16, 3)],
    [('Options (до 40 байт) + Padding, якщо Data Offset > 5', 32, 5)],
], 32)
header('fmt_udp.png', 'Заголовок UDP (8 байт)', [
    [('Source Port', 16, 0), ('Destination Port', 16, 1)],
    [('Length', 16, 2), ('Checksum', 16, 3)],
    [('Data (корисне навантаження)', 32, 5)],
], 32)

# інкапсуляція
fig, ax = plt.subplots(figsize=(10, 3.2))
ax.set_xlim(0, 10); ax.set_ylim(0, 3.4); ax.axis('off')
ax.text(5, 3.15, 'Інкапсуляція: що отримує сніфер', ha='center', fontsize=11, weight='bold')
parts = [('Ethernet\n14 байт', 1.6, 0), ('IPv4\n20-60 байт', 2.0, 1), ('TCP 20-60 / UDP 8 / ICMP 8', 2.6, 2), ('Дані програми', 2.2, 3)]
x = 0.8
for name, w, ci in parts:
    ax.add_patch(Rectangle((x, 1.4), w, 1.0, facecolor=COL[ci], edgecolor='black', lw=1.2))
    ax.text(x + w / 2, 1.9, name, ha='center', va='center')
    x += w
ax.annotate('', xy=(8.4, 1.1), xytext=(0.8, 1.1), arrowprops=dict(arrowstyle='<->'))
ax.text(4.6, 0.8, 'Ethernet-кадр (pcap-файл, Wireshark)', ha='center')
ax.annotate('', xy=(8.4, 0.45), xytext=(2.4, 0.45), arrowprops=dict(arrowstyle='<->', color='#c0392b'))
ax.text(5.4, 0.12, 'пакет, який повертає raw-сокет Windows (SIO_RCVALL): починається з IP-заголовка', ha='center', color='#c0392b')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'fmt_encapsulation.png'), dpi=130); plt.close(fig)

# блок-схема алгоритму
fig, ax = plt.subplots(figsize=(7.5, 9.2))
ax.set_xlim(0, 10); ax.set_ylim(0, 14); ax.axis('off')
steps = ['WSAStartup(MAKEWORD(2,2))', 'gethostname + gethostbyname → IP інтерфейсу', 'socket(AF_INET, SOCK_RAW, IPPROTO_IP)',
         'bind(sock, IP інтерфейсу, порт 0)', 'ioctlsocket(sock, SIO_RCVALL, RCVALL_ON)', 'recv(sock, buffer, 65536)  ← цикл',
         'Розбір: [Ethernet] → IPv4 (IHL, TTL, Protocol, checksum)', 'TCP / UDP / ICMP за полем Protocol → вивід у консоль', 'Ctrl+C / ліміт?', 'ioctlsocket(RCVALL_OFF), closesocket, WSACleanup']
y = 13.2
ys = []
for i, s in enumerate(steps):
    col = COL[0] if i < 5 else (COL[2] if i < 8 else COL[1])
    if i == 8:
        ax.add_patch(plt.Polygon([[5, y + 0.55], [8.2, y], [5, y - 0.55], [1.8, y]], facecolor=COL[3], edgecolor='black'))
    else:
        ax.add_patch(Rectangle((1.2, y - 0.4), 7.6, 0.8, facecolor=col, edgecolor='black'))
    ax.text(5, y, s, ha='center', va='center', fontsize=9)
    ys.append(y)
    if i < len(steps) - 1:
        ax.annotate('', xy=(5, y - 0.95 if i != 7 else y - 0.6), xytext=(5, y - 0.45 if i != 8 else y - 0.55), arrowprops=dict(arrowstyle='->'))
    y -= 1.4
ax.annotate('', xy=(0.9, ys[5]), xytext=(1.8, ys[8]), arrowprops=dict(arrowstyle='->', connectionstyle='arc3,rad=0.0'))
ax.plot([1.8, 0.7, 0.7], [ys[8], ys[8], ys[5]], color='black', lw=1)
ax.annotate('', xy=(1.2, ys[5]), xytext=(0.7, ys[5]), arrowprops=dict(arrowstyle='->'))
ax.text(0.45, (ys[5] + ys[8]) / 2, 'ні', rotation=90, va='center')
ax.text(5.35, ys[8] - 0.75, 'так', fontsize=9)
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'flowchart.png'), dpi=130); plt.close(fig)
print('ok')
