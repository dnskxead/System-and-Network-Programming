# Генерація sequence-діаграми взаємодії процесів (ImageMagick convert)
import subprocess
W, H = 1500, 1180
actors = [("Програма №3\n(генератор)", 120), ("Програма №1\n(бульбашка ↑)", 380),
          ("Програма №4\n(QuickSort ↓)", 640), ("Програма №2\n(вікно)", 900),
          ("Global\\\\MMF_MUTEX", 1160), ("data.dat (MMF)", 1390)]
FONT = "DejaVu-Sans"; FONTB = "DejaVu-Sans-Bold"
cmd = ["convert", "-size", f"{W}x{H}", "xc:white", "-font", FONT, "-pointsize", "17"]
def txt(x, y, s, bold=False, size=17, anchor="center", color="black"):
    cmd.extend(["-stroke", "none", "-font", FONTB if bold else FONT, "-pointsize", str(size), "-fill", color,
                "-gravity", "NorthWest", "-annotate", f"+{x}+{y}", s])
def centered(x, y, s, **kw):
    w = int(len(s) * kw.get("size", 17) * 0.58)
    txt(x - w // 2, y, s, **kw)
for name, x in actors:
    cmd += ["-fill", "#e8eef7", "-stroke", "#2b4a7a", "-strokewidth", "2",
            "-draw", f"roundrectangle {x-100},12 {x+100},82 8,8"]
    cmd += ["-stroke", "#999999", "-strokewidth", "1", "-draw", f"line {x},82 {x},{H-20}"]
    for i, line in enumerate(name.split("\n")):
        centered(x, 20 + i * 24, line, bold=True, size=16)
X = {n.split("\n")[0]: x for n, x in actors}
ax = [x for _, x in actors]
def arrow(x1, x2, y, label, color="#1b4f9c", dash=False):
    cmd.extend(["-stroke", color, "-strokewidth", "2", "-fill", color])
    if dash: cmd.extend(["-strokewidth", "1.5"])
    cmd.extend(["-draw", f"line {x1},{y} {x2},{y}"])
    d = 1 if x2 > x1 else -1
    cmd.extend(["-draw", f"polygon {x2},{y} {x2-12*d},{y-6} {x2-12*d},{y+6}"])
    cmd.extend(["-stroke", "none"])
    mid = (x1 + x2) // 2
    centered(mid, y - 22, label, size=14, color=color)
def note(x, y, w, h, s, fill="#fff3cd"):
    cmd.extend(["-stroke", "#b08900", "-strokewidth", "1", "-fill", fill,
                "-draw", f"rectangle {x},{y} {x+w},{y+h}", "-stroke", "none"])
    for i, line in enumerate(s.split("\n")):
        txt(x + 8, y + 6 + i * 20, line, size=14)
def section(y1, y2, label):
    cmd.extend(["-stroke", "#c0392b", "-strokewidth", "2", "-fill", "none",
                "-draw", f"rectangle {ax[4]-18},{y1} {ax[4]+18},{y2}", "-stroke", "none"])
    txt(ax[4]+26, y1+2, label, size=13, color="#c0392b")
y = 125
M, F = ax[4], ax[5]
# 1. Генератор
note(20, y-22, 200, 24, "1. Підготовчий етап", "#e0f0e0"); y += 38
arrow(ax[0], M, y, "WaitForSingleObject"); y += 40
arrow(ax[0], F, y, "CreateFile/WriteFile (data.dat)"); y += 40
arrow(ax[0], M, y, "ReleaseMutex"); y += 50
# 2. Перегляд
note(20, y-22, 360, 24, "2. Вікно: SetTimer 0,5 с (WM_TIMER → WM_PAINT)", "#e0f0e0"); y += 38
arrow(ax[3], M, y, "Wait (таймаут 1 с)"); y += 38
arrow(F, ax[3], y, "копія int[] з view", dash=True); y += 38
arrow(ax[3], M, y, "ReleaseMutex → TextOut('*')"); y += 52
# 3. Сортувальник 1
note(20, y-22, 560, 24, "3. Пробіл → 1: CreateFileMapping/MapViewOfFile; сесія сортування", "#e0f0e0"); y += 38
arrow(ax[1], M, y, "Wait(MMF_SORT_MUTEX) — сесія"); y += 40
sy = y
arrow(ax[1], M, y, "Wait(MMF_MUTEX)"); y += 38
arrow(ax[1], F, y, "прохід бульбашки у view"); y += 38
arrow(ax[1], F, y, "FlushViewOfFile"); y += 38
arrow(ax[1], M, y, "ReleaseMutex"); y += 8
section(sy-6, y+4, "критична\nсекція"); y += 30
note(ax[1]-90, y, 200, 28, "Sleep(1000) — поза секцією"); y += 78
# 4. Конкуренція
note(20, y-22, 700, 24, "4. Програма №4 одночасно: чекає завершення сесії, потім сортує ↓", "#e0f0e0"); y += 38
arrow(ax[2], M, y, "Wait(MMF_SORT_MUTEX)…", color="#c0392b"); y += 40
note(ax[2]-110, y-18, 230, 28, "блокується, поки №1 працює", "#f8d7da"); y += 44
arrow(ax[1], M, y, "ReleaseMutex(SORT) — кінець №1"); y += 40
arrow(ax[2], M, y, "захоплює SORT; Wait(MMF_MUTEX)"); y += 40
arrow(ax[2], F, y, "розбиття QuickSort + Flush"); y += 38
arrow(ax[2], M, y, "ReleaseMutex"); y += 50
# 5. Аварія
note(20, y-22, 700, 24, "5. Аварія процесу всередині секції → WAIT_ABANDONED", "#e0f0e0"); y += 38
arrow(ax[1], M, y, "TerminateProcess (mutex не відпущено)", color="#c0392b"); y += 40
arrow(ax[3], M, y, "Wait → WAIT_ABANDONED, перевірка даних", color="#c0392b"); y += 36
cmd += ["-stroke", "none", "diagram_sequence.png"]
subprocess.run(cmd, check=True)
print("ok", y)
