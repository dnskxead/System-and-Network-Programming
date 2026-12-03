/*
 * Файл:       prog1_sorter.c
 * Призначення: Програма №1 (консольна) - "Сортування даних". Після натискання
 *             пробілу відображає data.dat у пам'ять і сортує масив
 *             бульбашкою за зростанням; кожна ітерація (прохід) - окрема
 *             критична секція, після неї пауза 1 с (Sleep).
 * Автор:      Грицай Д.В.
 */
#include "mmf_common.h"

/* Очікування натискання клавіші: пробіл -> 1, Esc / Ctrl+C -> 0 */
static int nWaitForSpace(void) {
  HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
  DWORD  dwMode, dwRead;
  INPUT_RECORD Rec;
  char   chRead;

  if (!GetConsoleMode(hIn, &dwMode)) {
    /* stdin перенаправлено (не консоль): читаємо символи з потоку */
    while (!g_lStop && ReadFile(hIn, &chRead, 1, &dwRead, NULL) && dwRead == 1) {
      if (chRead == ' ') return 1;
      if (chRead == 27)  return 0;
    }
    return 0;
  }
  while (!g_lStop) {
    if (WaitForSingleObject(hIn, 200) != WAIT_OBJECT_0) {
      continue;
    }
    if (!ReadConsoleInputA(hIn, &Rec, 1, &dwRead) || dwRead == 0) {
      continue;
    }
    if (Rec.EventType == KEY_EVENT && Rec.Event.KeyEvent.bKeyDown) {
      if (Rec.Event.KeyEvent.wVirtualKeyCode == VK_SPACE)  return 1;
      if (Rec.Event.KeyEvent.wVirtualKeyCode == VK_ESCAPE) return 0;
    }
  }
  return 0;
}

/* Один прохід бульбашки (за зростанням); повертає кількість обмінів */
static int nBubblePass(int *lpiData, int nCount, int nPass, int nWiden) {
  int iIndex, nSwaps = 0;
  for (iIndex = 0; iIndex < nCount - 1 - nPass; iIndex++) {
    if (lpiData[iIndex] > lpiData[iIndex + 1]) {
      SwapInt(&lpiData[iIndex], &lpiData[iIndex + 1], nWiden);
      nSwaps++;
    }
  }
  return nSwaps;
}

int main(int nArgc, char **lpszArgv) {
  MMFOPTS Opt;
  MMFCTX  Ctx;
  int     nPass = 0, nSwaps, nSumBefore, nSumAfter;

  SetConsoleOutputCP(CP_UTF8);
  SetConsoleTitleW(L"Програма №1 - Сортування даних (бульбашка, за зростанням)");
  SetConsoleCtrlHandler(CtrlHandler, TRUE);
  MmfParseArgs(nArgc, lpszArgv, &Opt, 1000);

  printf("Hello Windows\n");
  printf("Програма №1: сортування бульбашкою за зростанням. Файл: %s%s\n",
         Opt.szPath, Opt.nSync ? "" : "  [РЕЖИМ --nosync: без mutex!]");
  if (!Opt.nAuto) {
    printf("Натисніть ПРОБІЛ, щоб почати сортування (Esc - вихід)...\n");
    fflush(stdout);
    if (!nWaitForSpace()) {
      printf("Вихід без сортування.\n");
      return 0;
    }
  }

  if (!nMmfOpen(&Ctx, &Opt, 1)) {
    printf("Роботу перервано через помилку.\n");
    return 1;
  }
  if (!nSortSessionEnter(&Ctx)) {
    MmfClose(&Ctx);
    printf("Роботу перервано.\n");
    return 1;
  }

  if (nMmfEnter(&Ctx, INFINITE)) {
    nSumBefore = nMmfSum(Ctx.lpiData, Ctx.nCount);
    PrintArray("Початковий масив: ", Ctx.lpiData, Ctx.nCount);
    MmfLeave(&Ctx, 0);
  } else {
    MmfClose(&Ctx);
    return 1;
  }

  for (;;) {
    int aiShow[MMF_MAX_ELEMS];
    if (g_lStop || !nMmfEnter(&Ctx, 30000)) {      /* ---- початок критичної секції ---- */
      printf("Сортування зупинено.\n");
      break;
    }
    nSwaps = nBubblePass(Ctx.lpiData, Ctx.nCount, nPass, !Opt.nSync);
    memcpy(aiShow, Ctx.lpiData, Ctx.nCount * sizeof(int));
    if (Opt.nCrash > 0 && nPass + 1 == Opt.nCrash) {
      /* тест: аварійне завершення всередині критичної секції - mutex не відпущено */
      printf("[ТЕСТ] Імітація аварії: процес завершується, не відпустивши mutex!\n");
      fflush(stdout);
      FlushViewOfFile(Ctx.lpiData, Ctx.nCount * sizeof(int));
      TerminateProcess(GetCurrentProcess(), 3);
    }
    MmfLeave(&Ctx, 1);                              /* ---- кінець: Flush + ReleaseMutex ---- */
    nPass++;
    printf("Ітерація %2d (обмінів %2d): ", nPass, nSwaps);
    PrintArray("", aiShow, Ctx.nCount);
    if (nSwaps == 0 || nPass >= Ctx.nCount) {
      nSumAfter = nMmfSum(aiShow, Ctx.nCount);
      printf("Контрольна сума: до %d, після %d%s\n", nSumBefore, nSumAfter,
             nSumBefore == nSumAfter ? " (збігається)" : "  <-- ДАНІ ПОШКОДЖЕНО (втрата/дублювання)");
      printf("Робота завершена\n");
      break;
    }
    Sleep(Opt.nDelay);                              /* затримка 1 с між ітераціями */
  }

  SortSessionLeave(&Ctx);
  MmfClose(&Ctx);
  return 0;
}

/* Кінець файлу prog1_sorter.c */
