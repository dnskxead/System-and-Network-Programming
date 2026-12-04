/*
 * Файл:        MainApp.cpp
 * Призначення: MainApp.exe - головна програма: статично підключає Interface.dll (CreateCompute), динамічно
 *              завантажує Compute.dll (GetModuleHandleW, LoadLibraryW, GetProcAddress, FreeLibrary), використовує
 *              стандартні бібліотеки <algorithm>, <chrono>, <thread> та Psapi, вимірює ресурси (пам'ять, потоки,
 *              час, CPU) і проводить серію експериментів із записом у CSV для побудови графіків.
 * Автор:       Грицай Д.В.
 */
#include "../Interface/Interface.h"
#include "../Interface/ConsoleOut.h"
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#define printf ConPrintf                      /* увесь вивід - через WriteConsoleW (кирилиця в будь-якій кодовій сторінці) */

/* ---------- глобальні змінні ---------- */
static HMODULE g_hCompute = NULL;                 /* дескриптор Compute.dll (NULL - не завантажено, "ми" її завантажили) */
static bool    g_bWeLoaded = false;               /* чи завантажили DLL саме ми (тоді й відвантажуємо)                    */
static int     g_nCpu = 1;                        /* кількість логічних процесорів                                       */

/* ---------- допоміжне ---------- */
static double NowMs() {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static std::vector<int> MakeData(size_t nCount) {
  std::vector<int> aData(nCount);
  unsigned uState = 12345;
  for (size_t i = 0; i < nCount; i++) { uState = uState * 1103515245u + 12345u; aData[i] = (int)((uState >> 8) % 1000000u); }
  return aData;
}

/* ---------- Монітор ресурсів: потік WinAPI (CreateThread), що періодично знімає показники процесу ---------- */
struct SAMPLE { double dTimeMs; double dWorkingSetMb; double dPrivateMb; int nThreads; double dCpuPct; };

struct MONITOR {
  std::atomic<bool>   bStop;
  std::vector<SAMPLE> aSamples;
  int                 nIntervalMs;
  double              dStartMs;
  HANDLE              hThread;
};

static int CountThreads() {                        /* кількість потоків поточного процесу (Toolhelp32) */
  HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (hSnap == INVALID_HANDLE_VALUE) return -1;
  THREADENTRY32 te;
  te.dwSize = sizeof(te);
  int nCount = 0;
  DWORD dwPid = GetCurrentProcessId();
  if (Thread32First(hSnap, &te)) do { if (te.th32OwnerProcessID == dwPid) nCount++; } while (Thread32Next(hSnap, &te));
  CloseHandle(hSnap);
  return nCount;
}

static double ProcessCpuMs() {                     /* сумарний процесорний час процесу (user+kernel), мс */
  FILETIME ftCreate, ftExit, ftKernel, ftUser;
  if (!GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &ftKernel, &ftUser)) return 0;
  ULARGE_INTEGER uK, uU;
  uK.LowPart = ftKernel.dwLowDateTime; uK.HighPart = ftKernel.dwHighDateTime;
  uU.LowPart = ftUser.dwLowDateTime;   uU.HighPart = ftUser.dwHighDateTime;
  return (double)(uK.QuadPart + uU.QuadPart) / 10000.0;
}

static DWORD WINAPI MonitorProc(LPVOID lpParam) {
  MONITOR *lpMon = (MONITOR *)lpParam;
  double dPrevWall = NowMs(), dPrevCpu = ProcessCpuMs();
  while (!lpMon->bStop.load()) {
    Sleep((DWORD)lpMon->nIntervalMs);
    PROCESS_MEMORY_COUNTERS_EX pmc;
    pmc.cb = sizeof(pmc);
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc));
    double dWall = NowMs(), dCpu = ProcessCpuMs();
    SAMPLE s;
    s.dTimeMs = dWall - lpMon->dStartMs;
    s.dWorkingSetMb = pmc.WorkingSetSize / 1048576.0;
    s.dPrivateMb = pmc.PrivateUsage / 1048576.0;
    s.nThreads = CountThreads();
    s.dCpuPct = dWall > dPrevWall ? 100.0 * (dCpu - dPrevCpu) / ((dWall - dPrevWall) * g_nCpu) : 0;   /* % від усіх процесорів */
    lpMon->aSamples.push_back(s);
    dPrevWall = dWall; dPrevCpu = dCpu;
  }
  return 0;
}

static void MonitorStart(MONITOR &mon, int nIntervalMs) {
  mon.bStop = false;
  mon.aSamples.clear();
  mon.nIntervalMs = nIntervalMs;
  mon.dStartMs = NowMs();
  mon.hThread = CreateThread(NULL, 0, MonitorProc, &mon, 0, NULL);
}

static void MonitorStop(MONITOR &mon) {
  mon.bStop = true;
  WaitForSingleObject(mon.hThread, 5000);
  CloseHandle(mon.hThread);
}

/* ---------- Динамічне завантаження Compute.dll ---------- */
static bool IsComputeLoaded() { return GetModuleHandleW(L"Compute.dll") != NULL; }

/* Завантажує Compute.dll, лише якщо її ще немає в пам'яті. Повертає фабрику або NULL. */
static CreateCompute_t LoadComputeDll() {
  HMODULE hExisting = GetModuleHandleW(L"Compute.dll");           /* перевірка: чи вже завантажена */
  if (hExisting) {
    g_hCompute = hExisting;
    g_bWeLoaded = false;                                         /* GetModuleHandle не збільшує лічильник - FreeLibrary не потрібен */
  } else {
    g_hCompute = LoadLibraryW(L"Compute.dll");
    if (!g_hCompute) {
      printf("LoadLibraryW(Compute.dll) не вдалося: код %lu\n", (unsigned long)GetLastError());
      return NULL;
    }
    g_bWeLoaded = true;
  }
  CreateCompute_t pfnCreate = (CreateCompute_t)GetProcAddress(g_hCompute, "CreateCompute");
  if (!pfnCreate) {
    printf("GetProcAddress(CreateCompute) не вдалося: код %lu\n", (unsigned long)GetLastError());
    if (g_bWeLoaded) FreeLibrary(g_hCompute);
    g_hCompute = NULL;
  }
  return pfnCreate;
}

static void UnloadComputeDll() {
  if (g_hCompute && g_bWeLoaded) FreeLibrary(g_hCompute);
  g_hCompute = NULL;
  g_bWeLoaded = false;
}

/* ---------- Сценарій 1: демонстрація життєвого циклу DLL ---------- */
static int RunDemo(int nThreads, size_t nSize) {
  printf("=== Демонстрація роботи з DLL ===\n");
  printf("Interface.dll (статичний імпорт): %s\n", InterfaceVersion());
  printf("GetModuleHandleW(Interface.dll) = %p  (завантажена разом із програмою)\n", (void *)GetModuleHandleW(L"Interface.dll"));
  printf("GetModuleHandleW(Compute.dll)   = %p  (ще не завантажена)\n", (void *)GetModuleHandleW(L"Compute.dll"));

  std::vector<int> aData = MakeData(nSize);
  PROCESS_MEMORY_COUNTERS pmc0; GetProcessMemoryInfo(GetCurrentProcess(), &pmc0, sizeof(pmc0));
  printf("\nДані: %zu чисел (%.1f МБ); робочий набір процесу %.1f МБ\n", nSize, nSize * 4 / 1048576.0, pmc0.WorkingSetSize / 1048576.0);

  /* сторонній (не власний) модуль: стандартна бібліотека <algorithm> + <chrono> */
  std::vector<int> aSorted = aData;
  auto tA = std::chrono::steady_clock::now();
  std::sort(aSorted.begin(), aSorted.end());
  double dStdMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tA).count();
  long long llChecksum = 0;
  for (size_t i = 0; i < aSorted.size(); i++) llChecksum += (long long)aSorted[i] * (long long)(i % 31 + 1);
  printf("std::sort (<algorithm>, у самій програмі): %.2f мс, контрольна сума %lld\n", dStdMs, llChecksum);

  /* еталонна реалізація з Interface.dll */
  ICompute *pRef = CreateCompute();                                /* статично імпортована фабрика */
  pRef->SetData(aData);
  pRef->Run(1);
  long long llRef = pRef->GetResult();
  printf("\nЕталон з Interface.dll: %s\n   сума парних = %lld, %.2f мс\n", pRef->GetVersion(), llRef, pRef->GetElapsedMs());
  pRef->Release();

  /* динамічне завантаження Compute.dll */
  printf("\n--- Динамічне підключення Compute.dll ---\n");
  CreateCompute_t pfnCreate = LoadComputeDll();
  if (!pfnCreate) return 1;
  printf("Compute.dll %s (HMODULE = %p), GetModuleHandleW(Compute.dll) = %p\n", g_bWeLoaded ? "завантажено LoadLibraryW" : "вже була в пам'яті", (void *)g_hCompute, (void *)GetModuleHandleW(L"Compute.dll"));
  int nBefore = CountThreads();
  ICompute *pObj = pfnCreate();
  printf("Створено об'єкт: %s\n", pObj->GetVersion());
  pObj->EnableLog(true);
  pObj->SetData(aData);
  pObj->SetMode(MODE_SUM_EVEN);
  pObj->Run(nThreads);
  printf("Сума парних (Compute.dll, %d потоків) = %lld, %.2f мс  -> %s\n", pObj->GetThreadsUsed(), pObj->GetResult(), pObj->GetElapsedMs(), pObj->GetResult() == llRef ? "збігається з еталоном" : "НЕ збігається!");
  pObj->SetMode(MODE_STD_SORT);
  pObj->Run(nThreads);
  printf("std::sort по частинах + злиття: контрольна сума = %lld, %.2f мс  -> %s\n", pObj->GetResult(), pObj->GetElapsedMs(), pObj->GetResult() == llChecksum ? "збігається з std::sort у програмі" : "НЕ збігається!");
  pObj->SetMode(MODE_QSORT);
  pObj->Run(nThreads);
  printf("qsort по частинах + злиття     : контрольна сума = %lld, %.2f мс  -> %s\n", pObj->GetResult(), pObj->GetElapsedMs(), pObj->GetResult() == llChecksum ? "збігається" : "НЕ збігається!");
  typedef int (*GetLive_t)();
  GetLive_t pfnLive = (GetLive_t)GetProcAddress(g_hCompute, "GetLiveObjects");
  if (pfnLive) printf("Живих об'єктів у Compute.dll: %d\n", pfnLive());
  pObj->EnableLog(false);
  pObj->Release();
  printf("Потоків у процесі: до %d, після Release %d\n", nBefore, CountThreads());

  /* відвантаження */
  UnloadComputeDll();
  printf("FreeLibrary виконано. GetModuleHandleW(Compute.dll) = %p  (%s)\n", (void *)GetModuleHandleW(L"Compute.dll"), IsComputeLoaded() ? "ще в пам'яті" : "DLL відвантажена");
  PROCESS_MEMORY_COUNTERS pmc1; GetProcessMemoryInfo(GetCurrentProcess(), &pmc1, sizeof(pmc1));
  printf("Робочий набір: %.1f МБ, пік %.1f МБ\n", pmc1.WorkingSetSize / 1048576.0, pmc1.PeakWorkingSetSize / 1048576.0);
  return 0;
}

/* ---------- Експерименти ---------- */
struct CONFIG { int nThreads; size_t nSize; int nIntensity; int nMemMb; int nDelayMs; int nSync; int nMode; int nBlock; };
struct RESULT { double dTimeMs, dPeakWsMb, dPeakPrivMb; int nPeakThreads; double dCpuPct; long long llResult; };

static RESULT RunOnce(const CONFIG &c, const std::vector<int> &aData, int nMonitorMs) {
  RESULT r = { 0, 0, 0, 0, 0, 0 };
  CreateCompute_t pfnCreate = LoadComputeDll();                  /* завантажуємо на запит ... */
  if (!pfnCreate) return r;
  ICompute *pObj = pfnCreate();
  pObj->SetData(aData);
  pObj->SetMode(c.nMode);
  pObj->SetIntensity(c.nIntensity);
  pObj->SetMemoryLoadMb(c.nMemMb);
  pObj->SetDelayMs(c.nDelayMs);
  pObj->SetSyncMode(c.nSync);
  pObj->SetBlockSize(c.nBlock);
  MONITOR mon;
  MonitorStart(mon, nMonitorMs);
  double dCpu0 = ProcessCpuMs(), dWall0 = NowMs();
  pObj->Run(c.nThreads);
  double dWall = NowMs() - dWall0, dCpu = ProcessCpuMs() - dCpu0;
  MonitorStop(mon);
  r.dTimeMs = pObj->GetElapsedMs();
  r.llResult = pObj->GetResult();
  for (const SAMPLE &s : mon.aSamples) {
    r.dPeakWsMb = std::max(r.dPeakWsMb, s.dWorkingSetMb);
    r.dPeakPrivMb = std::max(r.dPeakPrivMb, s.dPrivateMb);
    r.nPeakThreads = std::max(r.nPeakThreads, s.nThreads);
  }
  r.dCpuPct = dWall > 0 ? 100.0 * dCpu / (dWall * g_nCpu) : 0;
  pObj->Release();                                               /* ... і відвантажуємо після завершення */
  UnloadComputeDll();
  return r;
}

static RESULT RunMedian(const CONFIG &c, const std::vector<int> &aData, int nRepeats) {
  std::vector<RESULT> aRes;
  for (int i = 0; i < nRepeats; i++) aRes.push_back(RunOnce(c, aData, 10));
  std::sort(aRes.begin(), aRes.end(), [](const RESULT &a, const RESULT &b) { return a.dTimeMs < b.dTimeMs; });
  return aRes[aRes.size() / 2];
}

static long long Reference(const std::vector<int> &aData, int nMode) {   /* еталон з Interface.dll */
  ICompute *pRef = CreateCompute();
  pRef->SetData(aData);
  pRef->SetMode(nMode);
  pRef->Run(1);
  long long llRes = pRef->GetResult();
  pRef->Release();
  return llRes;
}

static FILE *g_fCsv = NULL;

static void Record(const char *szExp, const CONFIG &c, const RESULT &r, long long llRef) {
  fprintf(g_fCsv, "%s,%d,%zu,%d,%d,%d,%d,%d,%d,%.2f,%.1f,%.1f,%d,%.1f,%lld,%d\n", szExp, c.nThreads, c.nSize, c.nIntensity, c.nMemMb, c.nDelayMs,
          c.nSync, c.nMode, c.nBlock, r.dTimeMs, r.dPeakWsMb, r.dPeakPrivMb, r.nPeakThreads, r.dCpuPct, r.llResult, r.llResult == llRef ? 1 : 0);
  fflush(g_fCsv);
  printf("%-10s потоків=%-5d розмір=%-9zu інтенс.=%-4d пам'ять=%-5d затр.=%-3d синхр.=%d режим=%d | %9.2f мс, WS %7.1f МБ, потоків %4d, CPU %5.1f%% %s\n",
         szExp, c.nThreads, c.nSize, c.nIntensity, c.nMemMb, c.nDelayMs, c.nSync, c.nMode, r.dTimeMs, r.dPeakWsMb, r.nPeakThreads, r.dCpuPct, r.llResult == llRef ? "OK" : "ПОМИЛКА");
  fflush(stdout);
}

static int RunBenchmark(const char *szOut, bool bQuick) {
  g_fCsv = fopen(szOut, "wb");
  if (!g_fCsv) { printf("Не вдалося створити %s\n", szOut); return 1; }
  fprintf(g_fCsv, "experiment,threads,size,intensity,mem_mb,delay_ms,sync,mode,block,time_ms,peak_ws_mb,peak_private_mb,peak_threads,cpu_pct,result,ok\n");
  int nRep = bQuick ? 1 : 3;
  printf("Логічних процесорів (GetActiveProcessorCount): %d\n\n", g_nCpu);
  size_t nBase = bQuick ? 2000000 : 20000000;
  std::vector<int> aBase = MakeData(nBase);

  /* A. кількість потоків */
  long long llRefA = Reference(aBase, MODE_SUM_EVEN);
  int aThreads[] = { 1, 2, 4, 8, 12, 16, 20, 24, 32, 64, 128, 256, 512, 1024 };
  for (int nT : aThreads) { CONFIG c = { nT, nBase, 30, 0, 0, SYNC_LOCAL, MODE_SUM_EVEN, 4096 }; Record("A_threads", c, RunMedian(c, aBase, nRep), llRefA); }

  /* B. розмір вхідного масиву (сума, std::sort, qsort) */
  size_t aSizes[] = { 1000000, 2000000, 5000000, 10000000, 20000000, 50000000 };
  for (size_t nS : aSizes) {
    if (bQuick && nS > 5000000) continue;
    std::vector<int> aD = MakeData(nS);
    for (int nMode : { (int)MODE_SUM_EVEN, (int)MODE_STD_SORT, (int)MODE_QSORT }) {
      if (nMode != MODE_SUM_EVEN && nS > 20000000) continue;
      CONFIG c = { 8, nS, nMode == MODE_SUM_EVEN ? 10 : 0, 0, 0, SYNC_LOCAL, nMode, 4096 };
      Record("B_size", c, RunMedian(c, aD, nRep), Reference(aD, nMode));
    }
  }

  /* C. інтенсивність обчислень (1 потік і 8 потоків) */
  size_t nC = bQuick ? 2000000 : 10000000;
  std::vector<int> aC = MakeData(nC);
  long long llRefC = Reference(aC, MODE_SUM_EVEN);
  for (int nI : { 0, 5, 20, 50, 100, 200 }) for (int nT : { 1, 8 }) { CONFIG c = { nT, nC, nI, 0, 0, SYNC_LOCAL, MODE_SUM_EVEN, 4096 }; Record("C_intens", c, RunMedian(c, aC, nRep), llRefC); }

  /* D. штучне навантаження пам'яті */
  for (int nM : { 0, 128, 256, 512, 1024, 2048 }) { CONFIG c = { 8, nC, 10, nM, 0, SYNC_LOCAL, MODE_SUM_EVEN, 4096 }; Record("D_memory", c, RunMedian(c, aC, nRep), llRefC); }

  /* E. затримки потоків (sleep_for на блок) */
  size_t nE = 2000000;
  std::vector<int> aE = MakeData(nE);
  long long llRefE = Reference(aE, MODE_SUM_EVEN);
  for (int nD : { 0, 1, 2, 5 }) for (int nT : { 1, 8 }) { CONFIG c = { nT, nE, 5, 0, nD, SYNC_LOCAL, MODE_SUM_EVEN, 4096 }; Record("E_delay", c, RunMedian(c, aE, nRep), llRefE); }

  /* F. синхронізація: локально / mutex / atomic, дрібні блоки (16 елементів) */
  long long llRefF = Reference(aBase, MODE_SUM_EVEN);
  for (int nSync : { (int)SYNC_LOCAL, (int)SYNC_MUTEX, (int)SYNC_ATOMIC }) for (int nT : { 1, 2, 4, 8, 16, 32 }) {
    CONFIG c = { nT, nBase, 0, 0, 0, nSync, MODE_SUM_EVEN, 16 };
    Record("F_sync", c, RunMedian(c, aBase, nRep), llRefF);
  }
  fclose(g_fCsv);
  printf("\nРезультати записано у %s\n", szOut);
  return 0;
}

/* ---------- Часова шкала одного запуску (пам'ять і потоки в часі) ---------- */
static int RunTimeline(int nThreads, size_t nSize, int nMemMb, const char *szOut) {
  std::vector<int> aData = MakeData(nSize);
  CreateCompute_t pfnCreate = LoadComputeDll();
  if (!pfnCreate) return 1;
  ICompute *pObj = pfnCreate();
  pObj->SetData(aData);
  pObj->SetMode(MODE_SUM_EVEN);
  pObj->SetIntensity(40);
  pObj->SetMemoryLoadMb(nMemMb);
  MONITOR mon;
  MonitorStart(mon, 10);
  Sleep(300);                                                   /* "спокійний" початок */
  pObj->Run(nThreads);
  Sleep(300);                                                   /* після завершення */
  MonitorStop(mon);
  pObj->Release();
  UnloadComputeDll();
  FILE *f = fopen(szOut, "wb");
  if (!f) return 1;
  fprintf(f, "time_ms,working_set_mb,private_mb,threads,cpu_pct\n");
  for (const SAMPLE &s : mon.aSamples) fprintf(f, "%.1f,%.1f,%.1f,%d,%.1f\n", s.dTimeMs, s.dWorkingSetMb, s.dPrivateMb, s.nThreads, s.dCpuPct);
  fclose(f);
  printf("Часова шкала (%zu знімків) записана у %s: потоків %d, розмір %zu, навантаження пам'яті %d МБ\n", mon.aSamples.size(), szOut, nThreads, nSize, nMemMb);
  return 0;
}

static void Usage() {
  printf("MainApp - головна програма (Interface.dll + Compute.dll)\n\n"
         "  MainApp --demo [потоків] [розмір]          демонстрація: статичний імпорт, LoadLibraryW/GetProcAddress/FreeLibrary\n"
         "  MainApp --benchmark [файл.csv] [--quick]   серія експериментів A-F (потоки, розмір, інтенсивність, пам'ять, затримки, синхронізація)\n"
         "  MainApp --timeline потоків розмір МБ файл.csv   часова шкала пам'яті/потоків/CPU одного запуску\n"
         "  MainApp --check                            перевірка: чи завантажена Compute.dll\n");
}

int main(int nArgc, char **lpszArgv) {
  g_nCpu = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
  std::string szMode = nArgc > 1 ? lpszArgv[1] : "";
  if (szMode == "--demo")      return RunDemo(nArgc > 2 ? atoi(lpszArgv[2]) : 4, nArgc > 3 ? (size_t)atoll(lpszArgv[3]) : 5000000);
  if (szMode == "--benchmark") {
    const char *szOut = "results.csv";
    bool bQuick = false;
    for (int i = 2; i < nArgc; i++) { if (!strcmp(lpszArgv[i], "--quick")) bQuick = true; else szOut = lpszArgv[i]; }
    return RunBenchmark(szOut, bQuick);
  }
  if (szMode == "--timeline" && nArgc > 5) return RunTimeline(atoi(lpszArgv[2]), (size_t)atoll(lpszArgv[3]), atoi(lpszArgv[4]), lpszArgv[5]);
  if (szMode == "--check") {
    printf("Compute.dll у пам'яті: %s\n", IsComputeLoaded() ? "так" : "ні");
    return 0;
  }
  Usage();
  return szMode.empty() || szMode == "--help" ? 0 : 1;
}

/* Кінець файлу MainApp.cpp */
