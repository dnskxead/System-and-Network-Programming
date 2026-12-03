/*
 * Файл:       prog4_quicksort.c
 * Призначення: Програма №4 (додаткове завдання, консольна). Сортує той самий
 *             масив з data.dat іншим методом (QuickSort, ітеративний) і в
 *             зворотному напрямку (за спаданням). Кожне розбиття - окрема
 *             критична секція; уся робота захищена "сесією сортування".
 * Автор:      Грицай Д.В.
 */
#include "mmf_common.h"

typedef struct {
  int iLo;
  int iHi;
} RANGE;

/* Розбиття Ломуто за спаданням; повертає індекс опорного елемента */
static int nPartitionDesc(int *lpiData, int iLo, int iHi, int nWiden) {
  int nPivot = lpiData[iHi];
  int iStore = iLo, iIndex;
  for (iIndex = iLo; iIndex < iHi; iIndex++) {
    if (lpiData[iIndex] > nPivot) {
      SwapInt(&lpiData[iStore], &lpiData[iIndex], nWiden);
      iStore++;
    }
  }
  SwapInt(&lpiData[iStore], &lpiData[iHi], nWiden);
  return iStore;
}

int main(int nArgc, char **lpszArgv) {
  MMFOPTS Opt;
  MMFCTX  Ctx;
  RANGE   aStack[MMF_MAX_ELEMS];
  int     nTop = 0, nIter = 0, nSumBefore, nSumAfter;
  int     aiShow[MMF_MAX_ELEMS];

  SetConsoleOutputCP(CP_UTF8);
  SetConsoleTitleW(L"Програма №4 - QuickSort (за спаданням)");
  SetConsoleCtrlHandler(CtrlHandler, TRUE);
  MmfParseArgs(nArgc, lpszArgv, &Opt, 1000);
  printf("Програма №4: QuickSort за спаданням. Файл: %s%s\n",
         Opt.szPath, Opt.nSync ? "" : "  [РЕЖИМ --nosync: без mutex!]");

  if (!nMmfOpen(&Ctx, &Opt, 1)) {
    printf("Роботу перервано через помилку.\n");
    return 1;
  }
  printf("Очікування своєї черги на сортування (Global\\MMF_SORT_MUTEX)...\n");
  if (!nSortSessionEnter(&Ctx)) {
    MmfClose(&Ctx);
    printf("Роботу перервано.\n");
    return 1;
  }

  if (!nMmfEnter(&Ctx, INFINITE)) {
    SortSessionLeave(&Ctx);
    MmfClose(&Ctx);
    return 1;
  }
  nSumBefore = nMmfSum(Ctx.lpiData, Ctx.nCount);
  PrintArray("Початковий масив: ", Ctx.lpiData, Ctx.nCount);
  MmfLeave(&Ctx, 0);

  aStack[nTop].iLo = 0;
  aStack[nTop].iHi = Ctx.nCount - 1;
  nTop++;
  while (nTop > 0 && !g_lStop) {
    RANGE Cur = aStack[--nTop];
    int   iPivot;
    if (Cur.iLo >= Cur.iHi) {
      continue;
    }
    if (!nMmfEnter(&Ctx, 30000)) {                 /* ---- початок критичної секції ---- */
      printf("Сортування зупинено.\n");
      break;
    }
    iPivot = nPartitionDesc(Ctx.lpiData, Cur.iLo, Cur.iHi, !Opt.nSync);
    memcpy(aiShow, Ctx.lpiData, Ctx.nCount * sizeof(int));
    MmfLeave(&Ctx, 1);                             /* ---- кінець: Flush + ReleaseMutex ---- */
    nIter++;
    printf("Розбиття %2d [%d..%d] опора на %d: ", nIter, Cur.iLo, Cur.iHi, iPivot);
    PrintArray("", aiShow, Ctx.nCount);
    aStack[nTop].iLo = Cur.iLo;       aStack[nTop].iHi = iPivot - 1;  nTop++;
    aStack[nTop].iLo = iPivot + 1;    aStack[nTop].iHi = Cur.iHi;     nTop++;
    Sleep(Opt.nDelay);
  }

  if (nTop == 0 && !g_lStop) {
    nSumAfter = nMmfSum(aiShow, Ctx.nCount);
    printf("Контрольна сума: до %d, після %d%s\n", nSumBefore, nSumAfter,
           nSumBefore == nSumAfter ? " (збігається)" : "  <-- ДАНІ ПОШКОДЖЕНО (втрата/дублювання)");
    printf("Робота завершена\n");
  }
  SortSessionLeave(&Ctx);
  MmfClose(&Ctx);
  return 0;
}

/* Кінець файлу prog4_quicksort.c */
