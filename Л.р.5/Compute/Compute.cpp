/*
 * Файл:        Compute.cpp
 * Призначення: Compute.dll - реалізація ICompute: багатопотокові обчислення (std::thread):
 *              повний перебір (сума парних чисел), сортування std::sort або qsort по частинах із
 *              паралельним злиттям, штучне навантаження пам'яті, обмеження числа потоків, затримки та
 *              різні способи синхронізації. Експортує фабрику CreateCompute. Для журналу використовує
 *              функції Interface.dll (статичний імпорт).
 * Автор:       Грицай Д.В.
 */
#define COMPUTE_DLL_IMPL
#include "../Interface/Interface.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <vector>

static std::atomic<int> g_nLiveObjects(0);
static std::atomic<unsigned> g_uSink(0);       /* "приймач" штучних обчислень: не дає компілятору їх відкинути */   /* кількість живих об'єктів Compute у цій DLL */

static int CompareInt(const void *lpA, const void *lpB) {      /* порівняння для qsort */
  int nA = *(const int *)lpA, nB = *(const int *)lpB;
  return (nA > nB) - (nA < nB);
}

class Compute final : public ICompute {
public:
  Compute() { g_nLiveObjects++; }
  ~Compute() { g_nLiveObjects--; }

  void SetData(const std::vector<int> &aData) override { m_aData = aData; }

  void Run(int nThreads) override {
    int nCpu = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if (nThreads <= 0) nThreads = nCpu;                       /* 0 = за кількістю процесорів */
    if (nThreads > 4096) nThreads = 4096;
    if ((size_t)nThreads > m_aData.size() && !m_aData.empty()) nThreads = (int)m_aData.size();
    if (nThreads < 1) nThreads = 1;
    m_nThreadsUsed = nThreads;
    char szMsg[256];
    snprintf(szMsg, sizeof(szMsg), "Run: потоків=%d (процесорів %d), елементів=%zu, режим=%d, інтенсивність=%d, пам'ять=%d МБ, затримка=%d мс, синхронізація=%d",
             nThreads, nCpu, m_aData.size(), m_nMode, m_nIntensity, m_nMemMb, m_nDelayMs, m_nSync);
    ComputeLog("Compute", szMsg);

    auto tStart = std::chrono::steady_clock::now();
    /* штучне навантаження пам'яті: блоки по МБ, кожна сторінка (4 КБ) торкається, щоб потрапити в робочий набір */
    std::vector<std::vector<char> > aBlocks;
    for (int i = 0; i < m_nMemMb; i++) {
      aBlocks.emplace_back(1024 * 1024);
      for (size_t k = 0; k < aBlocks.back().size(); k += 4096) aBlocks.back()[k] = (char)i;
    }
    if (m_nMode == MODE_SUM_EVEN) RunSum(nThreads); else RunSort(nThreads);
    m_dElapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tStart).count();
    snprintf(szMsg, sizeof(szMsg), "Run завершено: результат=%lld, час=%.2f мс", m_llResult, m_dElapsedMs);
    ComputeLog("Compute", szMsg);
  }

  long long   GetResult() override { return m_llResult; }
  const char *GetVersion() override { return "Compute.dll 1.0 (багатопотокова реалізація ICompute, std::thread)"; }
  void        Release() override { delete this; }
  void        SetMode(int nMode) override { m_nMode = nMode; }
  void        SetIntensity(int nIter) override { m_nIntensity = nIter < 0 ? 0 : nIter; }
  void        SetMemoryLoadMb(int nMb) override { m_nMemMb = nMb < 0 ? 0 : nMb; }
  void        SetDelayMs(int nMs) override { m_nDelayMs = nMs < 0 ? 0 : nMs; }
  void        SetSyncMode(int nSync) override { m_nSync = nSync; }
  void        SetBlockSize(int nElems) override { m_nBlock = nElems < 1 ? 1 : nElems; }
  void        EnableLog(bool bEnable) override { ComputeLogEnable(bEnable); }
  double      GetElapsedMs() override { return m_dElapsedMs; }
  int         GetThreadsUsed() override { return m_nThreadsUsed; }

private:
  /* повний перебір: сума парних чисел із додатковим "навантаженням" (m_nIntensity ітерацій на елемент) */
  void RunSum(int nThreads) {
    const size_t BLOCK = (size_t)m_nBlock;
    size_t nCount = m_aData.size();
    std::atomic<long long> llAtomic(0);
    long long llShared = 0;
    std::mutex mtx;
    std::vector<long long> aLocal(nThreads, 0);
    std::vector<std::thread> aThreads;
    for (int iThread = 0; iThread < nThreads; iThread++) {
      size_t iBegin = nCount * iThread / nThreads, iEnd = nCount * (iThread + 1) / nThreads;
      aThreads.emplace_back([&, iThread, iBegin, iEnd]() {
        unsigned uSink = 1;
        long long llLocal = 0;
        for (size_t iPos = iBegin; iPos < iEnd; iPos += BLOCK) {
          size_t iStop = std::min(iEnd, iPos + BLOCK);
          long long llBlock = 0;
          for (size_t i = iPos; i < iStop; i++) {
            int nValue = m_aData[i];
            if ((nValue & 1) == 0) llBlock += nValue;
            for (int k = 0; k < m_nIntensity; k++) uSink = uSink * 1664525u + (unsigned)nValue;   /* штучна робота ЦП */
          }
          if (m_nSync == SYNC_MUTEX)       { std::lock_guard<std::mutex> lock(mtx); llShared += llBlock; }
          else if (m_nSync == SYNC_ATOMIC) { llAtomic += llBlock; }
          else                             { llLocal += llBlock; }
          if (m_nDelayMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(m_nDelayMs));
        }
        aLocal[iThread] = llLocal;
        g_uSink.fetch_add(uSink, std::memory_order_relaxed);
      });
    }
    for (std::thread &t : aThreads) t.join();
    m_llResult = llShared + llAtomic.load();
    for (long long llPart : aLocal) m_llResult += llPart;
  }

  /* сортування частин у потоках (std::sort або qsort), потім парне злиття у потоках; результат - контрольна сума */
  void RunSort(int nThreads) {
    std::vector<int> aWork = m_aData;           /* кожен запуск сортує свіжу копію вхідних даних */
    size_t nCount = aWork.size();
    std::vector<size_t> aEdges;
    for (int i = 0; i <= nThreads; i++) aEdges.push_back(nCount * i / nThreads);
    std::vector<std::thread> aThreads;
    for (int iThread = 0; iThread < nThreads; iThread++) {
      aThreads.emplace_back([&, iThread]() {
        int *lpBegin = aWork.data() + aEdges[iThread];
        size_t nLen = aEdges[iThread + 1] - aEdges[iThread];
        if (m_nMode == MODE_QSORT) qsort(lpBegin, nLen, sizeof(int), CompareInt);
        else std::sort(lpBegin, lpBegin + nLen);
        if (m_nDelayMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(m_nDelayMs));
      });
    }
    for (std::thread &t : aThreads) t.join();
    /* злиття сусідніх відсортованих діапазонів (по парах, паралельно) */
    while (aEdges.size() > 2) {
      std::vector<size_t> aNext;
      std::vector<std::thread> aMerge;
      for (size_t i = 0; i + 1 < aEdges.size(); i += 2) {
        aNext.push_back(aEdges[i]);
        if (i + 2 < aEdges.size()) {
          size_t iB = aEdges[i], iM = aEdges[i + 1], iE = aEdges[i + 2];
          aMerge.emplace_back([&aWork, iB, iM, iE]() {
            std::inplace_merge(aWork.begin() + iB, aWork.begin() + iM, aWork.begin() + iE);
          });
        }
      }
      aNext.push_back(aEdges.back());
      for (std::thread &t : aMerge) t.join();
      aEdges = aNext;
    }
    m_llResult = 0;
    for (size_t i = 0; i < nCount; i++) m_llResult += (long long)aWork[i] * (long long)(i % 31 + 1);
  }

  std::vector<int> m_aData;
  long long        m_llResult = 0;
  int              m_nMode = MODE_SUM_EVEN, m_nIntensity = 0, m_nMemMb = 0, m_nDelayMs = 0, m_nSync = SYNC_LOCAL, m_nThreadsUsed = 0, m_nBlock = 4096;
  double           m_dElapsedMs = 0;
};

extern "C" __declspec(dllexport) ICompute *CreateCompute() {
  return new Compute();
}

extern "C" __declspec(dllexport) int GetLiveObjects() {
  return g_nLiveObjects.load();
}

BOOL WINAPI DllMain(HINSTANCE hInst, DWORD dwReason, LPVOID) {
  if (dwReason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(hInst);
  return TRUE;
}

/* Кінець файлу Compute.cpp */
