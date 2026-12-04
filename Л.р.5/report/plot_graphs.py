# -*- coding: utf-8 -*-
"""Побудова графіків за результатами MainApp --benchmark та --timeline (matplotlib)."""
import csv, os
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

HERE = os.path.dirname(os.path.abspath(__file__))
LOGS = os.path.join(HERE, 'logs')
OUT = os.path.join(HERE, 'graphs')
os.makedirs(OUT, exist_ok=True)
plt.rcParams.update({'font.size': 10, 'axes.grid': True, 'grid.alpha': 0.3, 'figure.dpi': 130})


def load(name):
    with open(os.path.join(LOGS, name), encoding='utf8') as f:
        return list(csv.DictReader(f))


rows = load('results.csv')
for r in rows:
    for k in r:
        if k != 'experiment':
            r[k] = float(r[k])


def sel(exp, **kw):
    return [r for r in rows if r['experiment'] == exp and all(r[k] == v for k, v in kw.items())]


def fig2(title, fname, w=11, h=4.2):
    fig, ax = plt.subplots(1, 2, figsize=(w, h))
    fig.suptitle(title, fontsize=11)
    return fig, ax


# ---- A: потоки ----
A = sorted(sel('A_threads'), key=lambda r: r['threads'])
t1 = A[0]['time_ms']
fig, ax = fig2('Експеримент A: кількість потоків (повний перебір, 20 млн елементів, інтенсивність 30)', 'A1')
ax[0].plot([r['threads'] for r in A], [r['time_ms'] for r in A], 'o-', color='#1f77b4')
ax[0].set_xscale('log', base=2); ax[0].set_yscale('log'); ax[0].set_xlabel('Кількість потоків'); ax[0].set_ylabel('Час виконання, мс')
ax[0].set_title('Час виконання')
ax[1].plot([r['threads'] for r in A], [t1 / r['time_ms'] for r in A], 's-', color='#2ca02c', label='прискорення')
ax[1].plot([r['threads'] for r in A], [min(r['threads'], 20) for r in A], '--', color='gray', label='ідеал (до 20 процесорів)')
ax[1].set_xscale('log', base=2); ax[1].set_xlabel('Кількість потоків'); ax[1].set_ylabel('Прискорення відносно 1 потоку'); ax[1].legend(); ax[1].set_title('Прискорення')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'A1_time_speedup.png')); plt.close(fig)

fig, ax = fig2('Експеримент A: потоки, процесор і пам’ять', 'A2')
ax[0].plot([r['threads'] for r in A], [r['peak_threads'] for r in A], 'o-', color='#d62728', label='потоків у процесі (пік за знімками)')
ax[0].plot([r['threads'] for r in A], [r['threads'] + 1 for r in A], '--', color='gray', label='запитано + головний потік')
ax[0].set_xscale('log', base=2); ax[0].set_yscale('log'); ax[0].set_xlabel('Запитано потоків'); ax[0].set_ylabel('Потоків у процесі'); ax[0].legend(fontsize=8); ax[0].set_title('Кількість потоків')
ax[1].plot([r['threads'] for r in A], [r['cpu_pct'] for r in A], 'o-', color='#ff7f0e', label='CPU, % від усіх процесорів')
ax2 = ax[1].twinx(); ax2.plot([r['threads'] for r in A], [r['peak_ws_mb'] for r in A], 's--', color='#9467bd', label='робочий набір, МБ'); ax2.set_ylabel('Робочий набір, МБ'); ax2.grid(False)
ax[1].set_xscale('log', base=2); ax[1].set_xlabel('Запитано потоків'); ax[1].set_ylabel('Завантаження CPU, %'); ax[1].set_title('CPU та оперативна пам’ять')
h1, l1 = ax[1].get_legend_handles_labels(); h2, l2 = ax2.get_legend_handles_labels(); ax[1].legend(h1 + h2, l1 + l2, fontsize=8)
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'A2_threads_cpu_mem.png')); plt.close(fig)

# ---- B: розмір ----
fig, ax = fig2('Експеримент B: розмір вхідного масиву (8 потоків)', 'B')
for mode, lab, col in [(0, 'повний перебір (сума парних)', '#1f77b4'), (1, 'std::sort + злиття', '#2ca02c'), (2, 'qsort + злиття', '#d62728')]:
    S = sorted(sel('B_size', mode=mode), key=lambda r: r['size'])
    ax[0].plot([r['size'] / 1e6 for r in S], [r['time_ms'] for r in S], 'o-', color=col, label=lab)
    ax[1].plot([r['size'] / 1e6 for r in S], [r['peak_ws_mb'] for r in S], 'o-', color=col, label=lab)
ax[0].set_xscale('log'); ax[0].set_yscale('log'); ax[0].set_xlabel('Розмір масиву, млн елементів'); ax[0].set_ylabel('Час, мс'); ax[0].legend(fontsize=8); ax[0].set_title('Час виконання')
ax[1].set_xscale('log'); ax[1].set_xlabel('Розмір масиву, млн елементів'); ax[1].set_ylabel('Піковий робочий набір, МБ'); ax[1].set_title('Використання пам’яті')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'B_size.png')); plt.close(fig)

# ---- C: інтенсивність ----
fig, ax = fig2('Експеримент C: інтенсивність обчислень (10 млн елементів)', 'C')
for nt, col in [(1, '#1f77b4'), (8, '#2ca02c')]:
    S = sorted(sel('C_intens', threads=nt), key=lambda r: r['intensity'])
    ax[0].plot([r['intensity'] for r in S], [r['time_ms'] for r in S], 'o-', color=col, label=f'{nt} потік(ів)')
    ax[1].plot([r['intensity'] for r in S], [r['cpu_pct'] for r in S], 'o-', color=col, label=f'{nt} потік(ів)')
ax[0].set_xlabel('Інтенсивність (ітерацій на елемент)'); ax[0].set_ylabel('Час, мс'); ax[0].legend(); ax[0].set_title('Час виконання')
ax[1].set_xlabel('Інтенсивність (ітерацій на елемент)'); ax[1].set_ylabel('CPU, % від усіх процесорів'); ax[1].legend(); ax[1].set_title('Завантаження CPU')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'C_intensity.png')); plt.close(fig)

# ---- D: пам'ять ----
D = sorted(sel('D_memory'), key=lambda r: r['mem_mb'])
fig, ax = fig2('Експеримент D: штучне навантаження пам’яті (8 потоків, 10 млн елементів)', 'D')
ax[0].plot([r['mem_mb'] for r in D], [r['peak_ws_mb'] for r in D], 'o-', color='#9467bd', label='робочий набір (WorkingSetSize)')
if max(r['peak_private_mb'] for r in D) > 0:
    ax[0].plot([r['mem_mb'] for r in D], [r['peak_private_mb'] for r in D], 's--', color='#8c564b', label='приватна пам’ять (PrivateUsage)')
ax[0].set_xlabel('Виділено штучно, МБ'); ax[0].set_ylabel('Пік, МБ'); ax[0].legend(fontsize=8); ax[0].set_title('Пам’ять процесу')
ax[1].plot([r['mem_mb'] for r in D], [r['time_ms'] for r in D], 'o-', color='#1f77b4')
ax[1].set_xlabel('Виділено штучно, МБ'); ax[1].set_ylabel('Час, мс'); ax[1].set_title('Вплив на час виконання')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'D_memory.png')); plt.close(fig)

# ---- E: затримки ----
fig, ax = fig2('Експеримент E: затримка потоків sleep_for на блок (2 млн елементів, блок 4096)', 'E')
for nt, col in [(1, '#1f77b4'), (8, '#2ca02c')]:
    S = sorted(sel('E_delay', threads=nt), key=lambda r: r['delay_ms'])
    ax[0].plot([r['delay_ms'] for r in S], [r['time_ms'] for r in S], 'o-', color=col, label=f'{nt} потік(ів)')
    ax[1].plot([r['delay_ms'] for r in S], [r['cpu_pct'] for r in S], 'o-', color=col, label=f'{nt} потік(ів)')
ax[0].set_xlabel('Затримка на блок, мс'); ax[0].set_ylabel('Час, мс'); ax[0].legend(); ax[0].set_title('Час виконання')
ax[1].set_xlabel('Затримка на блок, мс'); ax[1].set_ylabel('CPU, % від усіх процесорів'); ax[1].legend(); ax[1].set_title('Завантаження CPU (потоки сплять)')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'E_delay.png')); plt.close(fig)

# ---- F: синхронізація ----
fig, ax = fig2('Експеримент F: синхронізація потоків (20 млн елементів, блок 16 елементів)', 'F')
for sync, lab, col in [(0, 'локальні суми (без синхронізації)', '#2ca02c'), (1, 'std::mutex на кожен блок', '#d62728'), (2, 'std::atomic на кожен блок', '#1f77b4')]:
    S = sorted(sel('F_sync', sync=sync), key=lambda r: r['threads'])
    ax[0].plot([r['threads'] for r in S], [r['time_ms'] for r in S], 'o-', color=col, label=lab)
    ax[1].plot([r['threads'] for r in S], [r['cpu_pct'] for r in S], 'o-', color=col, label=lab)
ax[0].set_xscale('log', base=2); ax[0].set_xlabel('Потоків'); ax[0].set_ylabel('Час, мс'); ax[0].legend(fontsize=8); ax[0].set_title('Час виконання')
ax[1].set_xscale('log', base=2); ax[1].set_xlabel('Потоків'); ax[1].set_ylabel('CPU, % від усіх процесорів'); ax[1].set_title('Завантаження CPU')
fig.tight_layout(); fig.savefig(os.path.join(OUT, 'F_sync.png')); plt.close(fig)

# ---- часові шкали ----
for name, title, out in [('timeline_8threads.csv', 'Часова шкала: 8 потоків, 20 млн елементів', 'T1_timeline_8.png'),
                         ('timeline_64threads_mem.csv', 'Часова шкала: 64 потоки, 20 млн елементів, штучно 1024 МБ', 'T2_timeline_64_mem.png')]:
    T = load(name)
    t = [float(r['time_ms']) / 1000 for r in T]
    fig, ax = plt.subplots(1, 3, figsize=(12, 3.8))
    fig.suptitle(title, fontsize=11)
    ax[0].plot(t, [float(r['working_set_mb']) for r in T], color='#9467bd', label='робочий набір')
    if max(float(r['private_mb']) for r in T) > 0:
        ax[0].plot(t, [float(r['private_mb']) for r in T], '--', color='#8c564b', label='приватна')
    ax[0].set_xlabel('Час, с'); ax[0].set_ylabel('МБ'); ax[0].legend(fontsize=8); ax[0].set_title('Оперативна пам’ять')
    ax[1].plot(t, [float(r['threads']) for r in T], color='#d62728'); ax[1].set_xlabel('Час, с'); ax[1].set_ylabel('Потоків'); ax[1].set_title('Кількість потоків')
    ax[2].plot(t, [float(r['cpu_pct']) for r in T], color='#ff7f0e'); ax[2].set_xlabel('Час, с'); ax[2].set_ylabel('CPU, %'); ax[2].set_title('Завантаження CPU')
    fig.tight_layout(); fig.savefig(os.path.join(OUT, out)); plt.close(fig)
print('graphs done')
