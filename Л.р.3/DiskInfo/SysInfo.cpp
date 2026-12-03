/*
 * Файл:        SysInfo.cpp
 * Призначення: розділ 8 (системні каталоги) та додаткове завдання E (процесор, архітектура, версія Windows).
 * Автор:       Грицай Д.В.
 */
#include "SysInfo.h"
#include <vector>

void ShowSystemDirs() {
  Title("8. Системні каталоги");
  wchar_t wszBuf[MAX_PATH + 1];
  UINT cch = GetSystemDirectoryW(wszBuf, MAX_PATH);
  Out("GetSystemDirectory   : %s\n", cch ? WideToUtf8(wszBuf).c_str() : ErrorText(GetLastError()).c_str());
  cch = GetWindowsDirectoryW(wszBuf, MAX_PATH);
  Out("GetWindowsDirectory  : %s\n", cch ? WideToUtf8(wszBuf).c_str() : ErrorText(GetLastError()).c_str());
  cch = GetTempPathW(MAX_PATH, wszBuf);
  Out("GetTempPath          : %s\n", cch ? WideToUtf8(wszBuf).c_str() : ErrorText(GetLastError()).c_str());
  cch = GetCurrentDirectoryW(MAX_PATH, wszBuf);
  Out("GetCurrentDirectory  : %s\n", cch ? WideToUtf8(wszBuf).c_str() : ErrorText(GetLastError()).c_str());
}

static const char *ArchName(WORD wArch) {
  switch (wArch) {
    case PROCESSOR_ARCHITECTURE_AMD64: return "x64 (AMD64)";
    case PROCESSOR_ARCHITECTURE_INTEL: return "x86 (Intel 32-bit)";
    case PROCESSOR_ARCHITECTURE_ARM:   return "ARM";
    case 12:                            return "ARM64";
    case PROCESSOR_ARCHITECTURE_IA64:  return "Itanium (IA-64)";
    default:                            return "невідома";
  }
}

typedef LONG (WINAPI *PFN_RTLGETVERSION)(OSVERSIONINFOW *);

void ShowCpuAndOs() {
  Title("E. Процесор і система (GetSystemInfo, GetNativeSystemInfo, GetVersionEx)");
  SYSTEM_INFO si, siNative;
  GetSystemInfo(&si);
  GetNativeSystemInfo(&siNative);
  Out("Архітектура (GetSystemInfo)       : %s\n", ArchName(si.wProcessorArchitecture));
  Out("Архітектура (GetNativeSystemInfo) : %s\n", ArchName(siNative.wProcessorArchitecture));
  Out("Логічних процесорів               : %lu\n", (unsigned long)siNative.dwNumberOfProcessors);

  /* Фізичні ядра: GetLogicalProcessorInformation */
  DWORD cb = 0;
  GetLogicalProcessorInformation(NULL, &cb);
  if (cb) {
    std::vector<BYTE> abBuf(cb);
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION *lpInfo = (SYSTEM_LOGICAL_PROCESSOR_INFORMATION *)abBuf.data();
    if (GetLogicalProcessorInformation(lpInfo, &cb)) {
      int nCores = 0, nPackages = 0;
      for (DWORD i = 0; i < cb / sizeof(*lpInfo); i++) {
        if (lpInfo[i].Relationship == RelationProcessorCore) nCores++;
        if (lpInfo[i].Relationship == RelationProcessorPackage) nPackages++;
      }
      Out("Фізичних ядер / процесорів        : %d / %d\n", nCores, nPackages);
    }
  }
  Out("Рівень / ревізія процесора        : %u / 0x%04X\n", (unsigned)siNative.wProcessorLevel, (unsigned)siNative.wProcessorRevision);
  Out("Розмір сторінки пам'яті           : %lu байт; гранулярність виділення: %lu байт\n", (unsigned long)siNative.dwPageSize, (unsigned long)siNative.dwAllocationGranularity);
  Out("Діапазон адрес користувача        : %p .. %p\n", siNative.lpMinimumApplicationAddress, siNative.lpMaximumApplicationAddress);

  wchar_t wszCpu[256] = L"";
  DWORD   cbCpu = sizeof(wszCpu);
  if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", RRF_RT_REG_SZ, NULL, wszCpu, &cbCpu) == ERROR_SUCCESS)
    Out("Модель процесора (реєстр)         : %s\n", WideToUtf8(wszCpu).c_str());

  /* GetVersionEx без маніфесту повертає «застарілу» версію; справжню дає RtlGetVersion */
  OSVERSIONINFOW vi;
  memset(&vi, 0, sizeof(vi));
  vi.dwOSVersionInfoSize = sizeof(vi);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  BOOL bOk = GetVersionExW(&vi);
#pragma GCC diagnostic pop
  if (bOk) Out("GetVersionEx                      : %lu.%lu (збірка %lu) %s\n", (unsigned long)vi.dwMajorVersion, (unsigned long)vi.dwMinorVersion, (unsigned long)vi.dwBuildNumber, WideToUtf8(vi.szCSDVersion).c_str());
  HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
  PFN_RTLGETVERSION pfnRtl = hNt ? (PFN_RTLGETVERSION)GetProcAddress(hNt, "RtlGetVersion") : NULL;
  if (pfnRtl) {
    OSVERSIONINFOW vr;
    memset(&vr, 0, sizeof(vr));
    vr.dwOSVersionInfoSize = sizeof(vr);
    if (pfnRtl(&vr) == 0) {
      const char *szName = vr.dwMajorVersion == 10 ? (vr.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10")
                         : (vr.dwMajorVersion == 6 && vr.dwMinorVersion == 3) ? "Windows 8.1"
                         : (vr.dwMajorVersion == 6 && vr.dwMinorVersion == 2) ? "Windows 8"
                         : (vr.dwMajorVersion == 6 && vr.dwMinorVersion == 1) ? "Windows 7" : "Windows";
      Out("RtlGetVersion (справжня версія): %lu.%lu.%lu - %s\n", (unsigned long)vr.dwMajorVersion, (unsigned long)vr.dwMinorVersion, (unsigned long)vr.dwBuildNumber, szName);
    }
  }
  BOOL bWow = FALSE;
  typedef BOOL (WINAPI *PFN_ISWOW64)(HANDLE, PBOOL);
  PFN_ISWOW64 pfnWow = (PFN_ISWOW64)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process");
  if (pfnWow && pfnWow(GetCurrentProcess(), &bWow)) Out("Процес виконується через WOW64     : %s\n", bWow ? "так (32-бітний на 64-бітній ОС)" : "ні");
}

/* Кінець файлу SysInfo.cpp */
