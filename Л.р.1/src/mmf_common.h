/*
 * Файл:       mmf_common.h
 * Призначення: спільні типи, глобальні змінні та функції для всіх програм
 *             лабораторної роботи №1 (відображення файлу data.dat у пам'ять,
 *             іменований mutex, обробка помилок, розбір аргументів).
 * Автор:      Грицай Д.В.
 */
#ifndef MMF_COMMON_H
#define MMF_COMMON_H

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define MMF_MUTEX_NAME      "Global\\MMF_MUTEX"
#define MMF_SORT_MUTEX_NAME "Global\\MMF_SORT_MUTEX"
#define MMF_DEFAULT_PATH    "data.dat"
#define MMF_MIN_VALUE       10
#define MMF_MAX_VALUE       100
#define MMF_MIN_COUNT       20
#define MMF_MAX_COUNT       30
#define MMF_MAX_ELEMS       4096
#define MMF_LOCK_OFFSET     0x40000000UL
#define MMF_SLICE_MS        250

/* Параметри командного рядка */
typedef struct {
  char szPath[MAX_PATH * 2]; /* шлях до data.dat (можна UNC: \\PC1\Shared\data.dat) */
  int  nSync;                /* 1 - використовувати mutex, 0 - режим --nosync        */
  int  nNet;                 /* 1 - мережний режим (блокування байтів + remap)       */
  int  nDelay;               /* затримка між ітераціями, мс                          */
  int  nAuto;                /* 1 - стартувати сортування без натискання пробілу     */
  int  nCount;               /* бажана кількість чисел (лише для генератора)         */
  int  nCrash;               /* N>0: імітація аварії на N-й ітерації (для тестів)    */
} MMFOPTS;

/* Контекст відображеного файлу */
typedef struct {
  HANDLE hFile;              /* дескриптор файлу data.dat                            */
  HANDLE hMap;               /* дескриптор об'єкта відображення                      */
  HANDLE hMutex;             /* Global\MMF_MUTEX - захист масиву                     */
  HANDLE hSortMutex;         /* Global\MMF_SORT_MUTEX - "сесія сортування"           */
  int   *lpiData;            /* вказівник на масив int[] у пам'яті (view)            */
  int    nCount;             /* кількість елементів масиву                           */
  int    nWritable;          /* 1 - відкрито на запис                                */
  int    nSync;              /* 1 - синхронізація увімкнена                          */
  int    nNet;               /* 1 - мережний режим                                   */
  int    nMutexHeld;         /* 1 - mutex зараз захоплено цим процесом               */
  int    nSortHeld;          /* 1 - захоплено сесію сортування                       */
  int    nFileLocked;        /* 1 - діє блокування діапазону байтів файлу            */
  int    nAbandoned;         /* 1 - mutex був "покинутий" аварійно завершеним процесом */
  char   szError[512];       /* текст останньої помилки (для вікна)                  */
} MMFCTX;


/* Виведення тексту UTF-8: у консоль - через WriteConsoleW (не залежить від кодової
   сторінки), у файл/канал - як є. Усі виклики printf нижче перенаправлені сюди. */
static int MmfPrintf(const char *szFormat, ...) {
  char    szBuf[4096];
  wchar_t wszBuf[4096];
  DWORD   dwMode, dwDone;
  int     nLen, nWide;
  HANDLE  hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  va_list lpArgs;
  va_start(lpArgs, szFormat);
  nLen = vsnprintf(szBuf, sizeof(szBuf), szFormat, lpArgs);
  va_end(lpArgs);
  if (nLen < 0) {
    return nLen;
  }
  if (nLen >= (int)sizeof(szBuf)) {
    nLen = (int)sizeof(szBuf) - 1;
  }
  if (GetConsoleMode(hOut, &dwMode)) {
    nWide = MultiByteToWideChar(CP_UTF8, 0, szBuf, nLen, wszBuf, 4096);
    WriteConsoleW(hOut, wszBuf, (DWORD)nWide, &dwDone, NULL);
  } else {
    WriteFile(hOut, szBuf, (DWORD)nLen, &dwDone, NULL);
  }
  return nLen;
}
#define printf MmfPrintf

/* Глобальна змінна: прапорець зупинки (Ctrl+C / закриття консолі) */
static volatile LONG g_lStop = 0;

/* Обробник Ctrl+C: лише піднімає прапорець, щоб цикли завершилися коректно */
static BOOL WINAPI CtrlHandler(DWORD dwCtrlType) {
  if (dwCtrlType == CTRL_C_EVENT || dwCtrlType == CTRL_BREAK_EVENT ||
      dwCtrlType == CTRL_CLOSE_EVENT) {
    InterlockedExchange(&g_lStop, 1);
    return TRUE;
  }
  return FALSE;
}

/* Формує текст помилки WinAPI (UTF-8), виводить його в консоль і зберігає в контексті */
static void MmfFail(MMFCTX *lpCtx, const char *szWhat) {
  DWORD   dwErr = GetLastError();
  wchar_t wszSys[256] = L"";
  char    szSys[512] = "";
  int     nLen;
  FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                 NULL, dwErr, 0, wszSys, 255, NULL);
  WideCharToMultiByte(CP_UTF8, 0, wszSys, -1, szSys, sizeof(szSys) - 1, NULL, NULL);
  nLen = (int)strlen(szSys);
  while (nLen > 0 && (szSys[nLen - 1] == '\r' || szSys[nLen - 1] == '\n' ||
                      szSys[nLen - 1] == ' ')) {
    szSys[--nLen] = 0;
  }
  if (lpCtx) {
    snprintf(lpCtx->szError, sizeof(lpCtx->szError),
             "%s (код %lu) %s", szWhat, (unsigned long)dwErr, szSys);
    printf("[ПОМИЛКА] %s\n", lpCtx->szError);
  } else {
    printf("[ПОМИЛКА] %s (код %lu) %s\n", szWhat, (unsigned long)dwErr, szSys);
  }
  fflush(stdout);
}

/* Розбір аргументів: [шлях] [--nosync] [--net] [--delay мс] [--auto] [--count N] [--crash N] */
static void MmfParseArgs(int nArgc, char **lpszArgv, MMFOPTS *lpOpt, int nDefDelay) {
  int iArg;
  memset(lpOpt, 0, sizeof(*lpOpt));
  strcpy(lpOpt->szPath, MMF_DEFAULT_PATH);
  lpOpt->nSync = 1;
  lpOpt->nDelay = nDefDelay;
  for (iArg = 1; iArg < nArgc; iArg++) {
    if (strcmp(lpszArgv[iArg], "--nosync") == 0) {
      lpOpt->nSync = 0;
    } else if (strcmp(lpszArgv[iArg], "--net") == 0) {
      lpOpt->nNet = 1;
    } else if (strcmp(lpszArgv[iArg], "--auto") == 0) {
      lpOpt->nAuto = 1;
    } else if (strcmp(lpszArgv[iArg], "--delay") == 0 && iArg + 1 < nArgc) {
      lpOpt->nDelay = atoi(lpszArgv[++iArg]);
    } else if (strcmp(lpszArgv[iArg], "--count") == 0 && iArg + 1 < nArgc) {
      lpOpt->nCount = atoi(lpszArgv[++iArg]);
    } else if (strcmp(lpszArgv[iArg], "--crash") == 0 && iArg + 1 < nArgc) {
      lpOpt->nCrash = atoi(lpszArgv[++iArg]);
    } else if (strncmp(lpszArgv[iArg], "--", 2) != 0) {
      strncpy(lpOpt->szPath, lpszArgv[iArg], sizeof(lpOpt->szPath) - 1);
    }
  }
  /* Шлях виду \\сервер\ресурс\... автоматично вмикає мережний режим */
  if (lpOpt->szPath[0] == '\\' && lpOpt->szPath[1] == '\\') {
    lpOpt->nNet = 1;
  }
}

/* Перевірка даних: усі значення у діапазоні 10..100 (захист від пошкодження) */
static int nMmfValidate(const int *lpiData, int nCount) {
  int iIndex;
  for (iIndex = 0; iIndex < nCount; iIndex++) {
    if (lpiData[iIndex] < MMF_MIN_VALUE || lpiData[iIndex] > MMF_MAX_VALUE) {
      return 0;
    }
  }
  return 1;
}

/* Сума елементів - контрольна сума для виявлення втрати/дублювання чисел */
static int nMmfSum(const int *lpiData, int nCount) {
  int iIndex, nSum = 0;
  for (iIndex = 0; iIndex < nCount; iIndex++) {
    nSum += lpiData[iIndex];
  }
  return nSum;
}

/* Створює (або відкриває) іменований mutex; ERROR_ALREADY_EXISTS - не помилка */
static HANDLE hMmfCreateMutex(const char *szName) {
  return CreateMutexA(NULL, FALSE, szName);
}

/* Закриття: звільняє view, mutex-и, відображення та файл (безпечно для часткового контексту) */
static void MmfClose(MMFCTX *lpCtx) {
  if (lpCtx->nMutexHeld && lpCtx->hMutex) {
    ReleaseMutex(lpCtx->hMutex);
    lpCtx->nMutexHeld = 0;
  }
  if (lpCtx->nSortHeld && lpCtx->hSortMutex) {
    ReleaseMutex(lpCtx->hSortMutex);
    lpCtx->nSortHeld = 0;
  }
  if (lpCtx->lpiData) {
    UnmapViewOfFile(lpCtx->lpiData);
    lpCtx->lpiData = NULL;
  }
  if (lpCtx->hMap) {
    CloseHandle(lpCtx->hMap);
    lpCtx->hMap = NULL;
  }
  if (lpCtx->hFile && lpCtx->hFile != INVALID_HANDLE_VALUE) {
    CloseHandle(lpCtx->hFile);
    lpCtx->hFile = INVALID_HANDLE_VALUE;
  }
  if (lpCtx->hMutex) {
    CloseHandle(lpCtx->hMutex);
    lpCtx->hMutex = NULL;
  }
  if (lpCtx->hSortMutex) {
    CloseHandle(lpCtx->hSortMutex);
    lpCtx->hSortMutex = NULL;
  }
}

/* Вхід у критичну секцію: mutex [+ блокування байтів у мережному режимі] [+ view] */
static int nMmfEnter(MMFCTX *lpCtx, DWORD dwTimeoutMs) {
  DWORD dwWaited = 0;
  if (lpCtx->hMutex) {
    for (;;) {
      DWORD dwRes = WaitForSingleObject(lpCtx->hMutex, MMF_SLICE_MS);
      if (dwRes == WAIT_OBJECT_0) {
        break;
      }
      if (dwRes == WAIT_ABANDONED) {
        /* попередній власник завершився, не відпустивши mutex: дані треба перевірити */
        lpCtx->nAbandoned = 1;
        printf("[УВАГА] Mutex покинуто аварійно завершеним процесом (WAIT_ABANDONED)\n");
        break;
      }
      if (dwRes == WAIT_FAILED) {
        MmfFail(lpCtx, "WaitForSingleObject(mutex)");
        return 0;
      }
      dwWaited += MMF_SLICE_MS;
      if (g_lStop) {
        return 0;
      }
      if (dwTimeoutMs != INFINITE && dwWaited >= dwTimeoutMs) {
        snprintf(lpCtx->szError, sizeof(lpCtx->szError),
                 "Mutex не отримано за %lu мс (можливий deadlock)", (unsigned long)dwTimeoutMs);
        return 0;
      }
    }
    lpCtx->nMutexHeld = 1;
  }
  if (lpCtx->nNet) {
    if (lpCtx->hMutex) {
      OVERLAPPED ov;
      memset(&ov, 0, sizeof(ov));
      ov.Offset = MMF_LOCK_OFFSET;
      if (!LockFileEx(lpCtx->hFile, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &ov)) {
        MmfFail(lpCtx, "LockFileEx");
        ReleaseMutex(lpCtx->hMutex);
        lpCtx->nMutexHeld = 0;
        return 0;
      }
      lpCtx->nFileLocked = 1;
    }
    /* у мережі view створюється заново в кожній секції (когерентність SMB) */
    lpCtx->lpiData = (int *)MapViewOfFile(lpCtx->hMap,
                       lpCtx->nWritable ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0);
    if (!lpCtx->lpiData) {
      MmfFail(lpCtx, "MapViewOfFile");
      if (lpCtx->nFileLocked) {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof(ov));
        ov.Offset = MMF_LOCK_OFFSET;
        UnlockFileEx(lpCtx->hFile, 0, 1, 0, &ov);
        lpCtx->nFileLocked = 0;
      }
      if (lpCtx->nMutexHeld) {
        ReleaseMutex(lpCtx->hMutex);
        lpCtx->nMutexHeld = 0;
      }
      return 0;
    }
  }
  return 1;
}

/* Вихід з критичної секції; nDirty=1 - змінені дані скидаються на диск */
static void MmfLeave(MMFCTX *lpCtx, int nDirty) {
  if (nDirty && lpCtx->nWritable && lpCtx->lpiData) {
    if (!FlushViewOfFile(lpCtx->lpiData, (SIZE_T)lpCtx->nCount * sizeof(int))) {
      MmfFail(lpCtx, "FlushViewOfFile");
    }
  }
  if (lpCtx->nNet) {
    if (lpCtx->lpiData) {
      UnmapViewOfFile(lpCtx->lpiData);
      lpCtx->lpiData = NULL;
    }
    if (nDirty && lpCtx->nWritable) {
      FlushFileBuffers(lpCtx->hFile);
    }
    if (lpCtx->nFileLocked) {
      OVERLAPPED ov;
      memset(&ov, 0, sizeof(ov));
      ov.Offset = MMF_LOCK_OFFSET;
      UnlockFileEx(lpCtx->hFile, 0, 1, 0, &ov);
      lpCtx->nFileLocked = 0;
    }
  }
  if (lpCtx->nMutexHeld) {
    ReleaseMutex(lpCtx->hMutex);
    lpCtx->nMutexHeld = 0;
  }
}

/* Відкриття data.dat + створення відображення + перевірки з завдання (п. 1-6) */
static int nMmfOpen(MMFCTX *lpCtx, const MMFOPTS *lpOpt, int nWritable) {
  DWORD dwAttr;
  LARGE_INTEGER liSize;
  memset(lpCtx, 0, sizeof(*lpCtx));
  lpCtx->hFile = INVALID_HANDLE_VALUE;
  lpCtx->nWritable = nWritable;
  lpCtx->nSync = lpOpt->nSync;
  lpCtx->nNet = lpOpt->nNet;

  if (lpOpt->nSync) {                                   /* п. 4: чи доступний mutex */
    lpCtx->hMutex = hMmfCreateMutex(MMF_MUTEX_NAME);
    if (!lpCtx->hMutex) {
      MmfFail(lpCtx, "CreateMutex(Global\\MMF_MUTEX)");
      return 0;
    }
    lpCtx->hSortMutex = hMmfCreateMutex(MMF_SORT_MUTEX_NAME);
    if (!lpCtx->hSortMutex) {
      MmfFail(lpCtx, "CreateMutex(Global\\MMF_SORT_MUTEX)");
      MmfClose(lpCtx);
      return 0;
    }
  }

  dwAttr = GetFileAttributesA(lpOpt->szPath);           /* п. 1: чи існує файл */
  if (dwAttr == INVALID_FILE_ATTRIBUTES) {
    MmfFail(lpCtx, "Файл не існує або недоступний (спершу запустіть програму №3)");
    MmfClose(lpCtx);
    return 0;
  }

  lpCtx->hFile = CreateFileA(lpOpt->szPath,
                    GENERIC_READ | (nWritable ? GENERIC_WRITE : 0),
                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
  if (lpCtx->hFile == INVALID_HANDLE_VALUE) {
    MmfFail(lpCtx, "CreateFile");
    MmfClose(lpCtx);
    return 0;
  }

  if (!GetFileSizeEx(lpCtx->hFile, &liSize) || liSize.QuadPart <= 0 ||   /* п. 6 */
      (liSize.QuadPart % (LONGLONG)sizeof(int)) != 0 ||
      liSize.QuadPart / (LONGLONG)sizeof(int) > MMF_MAX_ELEMS) {
    snprintf(lpCtx->szError, sizeof(lpCtx->szError),
             "Розмір файлу некоректний (порожній, не кратний 4 або завеликий)");
    printf("[ПОМИЛКА] %s\n", lpCtx->szError);
    MmfClose(lpCtx);
    return 0;
  }
  lpCtx->nCount = (int)(liSize.QuadPart / (LONGLONG)sizeof(int));

  lpCtx->hMap = CreateFileMappingA(lpCtx->hFile, NULL,        /* п. 2 */
                  nWritable ? PAGE_READWRITE : PAGE_READONLY, 0, 0, NULL);
  if (!lpCtx->hMap) {
    MmfFail(lpCtx, "CreateFileMapping");
    MmfClose(lpCtx);
    return 0;
  }

  if (!lpCtx->nNet) {                                   /* п. 3: view у локальному режимі */
    lpCtx->lpiData = (int *)MapViewOfFile(lpCtx->hMap,
                       nWritable ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0);
    if (!lpCtx->lpiData) {
      MmfFail(lpCtx, "MapViewOfFile");
      MmfClose(lpCtx);
      return 0;
    }
  }

  /* перевірка вмісту всередині критичної секції */
  if (!nMmfEnter(lpCtx, 10000)) {
    if (lpCtx->szError[0] == 0) {
      snprintf(lpCtx->szError, sizeof(lpCtx->szError), "Не вдалося увійти в критичну секцію");
    }
    MmfClose(lpCtx);
    return 0;
  }
  if (!nMmfValidate(lpCtx->lpiData, lpCtx->nCount)) {
    snprintf(lpCtx->szError, sizeof(lpCtx->szError),
             "Дані пошкоджені: знайдено значення поза діапазоном %d..%d",
             MMF_MIN_VALUE, MMF_MAX_VALUE);
    printf("[ПОМИЛКА] %s\n", lpCtx->szError);
    MmfLeave(lpCtx, 0);
    MmfClose(lpCtx);
    return 0;
  }
  MmfLeave(lpCtx, 0);
  return 1;
}

/* "Сесія сортування": лише один сортувальник працює з масивом від початку до кінця */
static int nSortSessionEnter(MMFCTX *lpCtx) {
  DWORD dwWaitedMs = 0;
  if (!lpCtx->hSortMutex) {
    return 1;
  }
  for (;;) {
    DWORD dwRes = WaitForSingleObject(lpCtx->hSortMutex, 500);
    if (dwRes == WAIT_OBJECT_0 || dwRes == WAIT_ABANDONED) {
      if (dwRes == WAIT_ABANDONED) {
        printf("[УВАГА] Попередній сортувальник завершився аварійно (WAIT_ABANDONED), дані перевіряються\n");
        lpCtx->nAbandoned = 1;
      }
      lpCtx->nSortHeld = 1;
      return 1;
    }
    if (dwRes == WAIT_FAILED) {
      MmfFail(lpCtx, "WaitForSingleObject(sort mutex)");
      return 0;
    }
    if (g_lStop) {
      return 0;
    }
    dwWaitedMs += 500;
    if (dwWaitedMs % 5000 == 0) {
      printf("  ...інший сортувальник працює з масивом, очікування (%lu с)\n",
             (unsigned long)(dwWaitedMs / 1000));
      fflush(stdout);
    }
  }
}

static void SortSessionLeave(MMFCTX *lpCtx) {
  if (lpCtx->nSortHeld) {
    ReleaseMutex(lpCtx->hSortMutex);
    lpCtx->nSortHeld = 0;
  }
}

/* Виведення масиву в консоль одним рядком */
static void PrintArray(const char *szLabel, const int *lpiData, int nCount) {
  int iIndex;
  printf("%s", szLabel);
  for (iIndex = 0; iIndex < nCount; iIndex++) {
    printf("%d ", lpiData[iIndex]);
  }
  printf("\n");
  fflush(stdout);
}

/* Обмін елементів; у режимі --nosync пауза між читанням і записом розширює "вікно гонки" */
static void SwapInt(int *lpiA, int *lpiB, int nWiden) {
  int iTmp = *lpiA;
  if (nWiden) {
    Sleep(5);
  }
  *lpiA = *lpiB;
  *lpiB = iTmp;
}

#endif /* MMF_COMMON_H */
/* Кінець файлу mmf_common.h */
