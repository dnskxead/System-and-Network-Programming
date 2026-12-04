/*
 * Файл:        Interface.cpp
 * Призначення: Interface.dll - експортує фабрику CreateCompute (еталонна однопотокова реалізація
 *              ICompute), версію інтерфейсу та спільний журнал для всіх модулів.
 *              DLL підключається до EXE статично (бібліотека імпорту) і завантажується разом із програмою.
 * Автор:       Грицай Д.В.
 */
#define INTERFACE_EXPORTS
#include "Interface.h"
#include "ConsoleOut.h"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

static bool       g_bLogEnabled = false;      /* чи ведеться журнал                       */
static std::mutex g_mtxLog;                   /* захист запису в журнал від кількох потоків */

static std::string Stamp() {
  SYSTEMTIME st;
  char szBuf[32];
  GetLocalTime(&st);
  snprintf(szBuf, sizeof(szBuf), "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
  return szBuf;
}

extern "C" INTERFACE_API void ComputeLogEnable(bool bEnable) {
  g_bLogEnabled = bEnable;
}

/* Запис рядка в консоль і файл compute.log (UTF-8) */
extern "C" INTERFACE_API void ComputeLog(const char *szSource, const char *szMessage) {
  if (!g_bLogEnabled) return;
  std::lock_guard<std::mutex> lock(g_mtxLog);
  std::string szLine = Stamp() + " [" + szSource + "] " + szMessage + "\n";
  ConOutText(szLine.c_str(), (int)szLine.size());
  FILE *f = fopen("compute.log", "ab");
  if (f) { fwrite(szLine.data(), 1, szLine.size(), f); fclose(f); }
}

extern "C" INTERFACE_API const char *InterfaceVersion() {
  return "Interface.dll 1.0 (ICompute v1)";
}

/* Еталонна однопотокова реалізація: використовується, коли Compute.dll недоступна */
class ReferenceCompute final : public ICompute {
public:
  void SetData(const std::vector<int> &aData) override { m_aData = aData; }
  void Run(int) override {
    auto tStart = std::chrono::steady_clock::now();
    m_llResult = 0;
    if (m_nMode == MODE_SUM_EVEN) {
      for (int nValue : m_aData) if ((nValue & 1) == 0) m_llResult += nValue;
    } else {
      std::vector<int> aCopy = m_aData;
      std::sort(aCopy.begin(), aCopy.end());
      for (size_t i = 0; i < aCopy.size(); i++) m_llResult += (long long)aCopy[i] * (long long)(i % 31 + 1);
    }
    m_dElapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tStart).count();
    ComputeLog("Interface", "еталонна реалізація: обчислення завершено");
  }
  long long   GetResult() override { return m_llResult; }
  const char *GetVersion() override { return "ReferenceCompute 1.0 (Interface.dll, 1 потік)"; }
  void        Release() override { delete this; }
  void        SetMode(int nMode) override { m_nMode = nMode == MODE_SUM_EVEN ? MODE_SUM_EVEN : MODE_STD_SORT; }
  void        SetIntensity(int) override {}
  void        SetMemoryLoadMb(int) override {}
  void        SetDelayMs(int) override {}
  void        SetSyncMode(int) override {}
  void        SetBlockSize(int) override {}
  void        EnableLog(bool bEnable) override { ComputeLogEnable(bEnable); }
  double      GetElapsedMs() override { return m_dElapsedMs; }
  int         GetThreadsUsed() override { return 1; }
private:
  std::vector<int> m_aData;
  long long        m_llResult = 0;
  int              m_nMode = MODE_SUM_EVEN;
  double           m_dElapsedMs = 0;
};

extern "C" INTERFACE_API ICompute *CreateCompute() {
  return new ReferenceCompute();
}

/* Точка входу DLL: нічого не ініціалізує, лише дозволяє відключити сповіщення про потоки */
BOOL WINAPI DllMain(HINSTANCE hInst, DWORD dwReason, LPVOID) {
  if (dwReason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(hInst);
  return TRUE;
}

/* Кінець файлу Interface.cpp */
