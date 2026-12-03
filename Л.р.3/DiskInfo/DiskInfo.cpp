/*
 * Файл:        DiskInfo.cpp
 * Призначення: реалізація розділів 1-4 та додаткових C, D утиліти DiskInfo (диски, типи,
 *              файлові системи, вільний простір, SSD/HDD, точки монтування томів).
 * Автор:       Грицай Д.В.
 */
#include "DiskInfo.h"
#include <winioctl.h>
#include <vector>

/* Прапори файлової системи (значення з winnt.h; частину задано явно для старих заголовків) */
#ifndef FILE_SUPPORTS_TRANSACTIONS
#define FILE_SUPPORTS_TRANSACTIONS 0x00200000
#endif
#ifndef FILE_SUPPORTS_HARD_LINKS
#define FILE_SUPPORTS_HARD_LINKS 0x00400000
#endif
#ifndef FILE_SUPPORTS_EXTENDED_ATTRIBUTES
#define FILE_SUPPORTS_EXTENDED_ATTRIBUTES 0x00800000
#endif
#ifndef FILE_SUPPORTS_OPEN_BY_FILE_ID
#define FILE_SUPPORTS_OPEN_BY_FILE_ID 0x01000000
#endif
#ifndef FILE_SUPPORTS_USN_JOURNAL
#define FILE_SUPPORTS_USN_JOURNAL 0x02000000
#endif
#ifndef FILE_SUPPORTS_BLOCK_REFCOUNTING
#define FILE_SUPPORTS_BLOCK_REFCOUNTING 0x08000000
#endif

struct FSFLAG {
  DWORD       dwMask;
  const char *szName;
  const char *szMeaning;
};

static const FSFLAG g_aFsFlags[] = {
  { FILE_CASE_SENSITIVE_SEARCH,     "FILE_CASE_SENSITIVE_SEARCH",     "пошук імен з урахуванням регістру (case sensitive)" },
  { FILE_CASE_PRESERVED_NAMES,      "FILE_CASE_PRESERVED_NAMES",      "зберігає регістр літер в іменах" },
  { FILE_UNICODE_ON_DISK,           "FILE_UNICODE_ON_DISK",           "імена файлів зберігаються в Unicode" },
  { FILE_PERSISTENT_ACLS,           "FILE_PERSISTENT_ACLS",           "списки контролю доступу ACL (права користувачів)" },
  { FILE_FILE_COMPRESSION,          "FILE_FILE_COMPRESSION",          "стиснення окремих файлів і каталогів" },
  { FILE_VOLUME_QUOTAS,             "FILE_VOLUME_QUOTAS",             "дискові квоти користувачів" },
  { FILE_SUPPORTS_SPARSE_FILES,     "FILE_SUPPORTS_SPARSE_FILES",     "розріджені (sparse) файли" },
  { FILE_SUPPORTS_REPARSE_POINTS,   "FILE_SUPPORTS_REPARSE_POINTS",   "точки повторного розбору (symlink, junction)" },
  { FILE_SUPPORTS_REMOTE_STORAGE,   "FILE_SUPPORTS_REMOTE_STORAGE",   "віддалене сховище (HSM)" },
  { FILE_VOLUME_IS_COMPRESSED,      "FILE_VOLUME_IS_COMPRESSED",      "том повністю стиснений" },
  { FILE_SUPPORTS_OBJECT_IDS,       "FILE_SUPPORTS_OBJECT_IDS",       "ідентифікатори об'єктів" },
  { FILE_SUPPORTS_ENCRYPTION,       "FILE_SUPPORTS_ENCRYPTION",       "шифрування файлів EFS" },
  { FILE_NAMED_STREAMS,             "FILE_NAMED_STREAMS",             "іменовані потоки даних (ADS)" },
  { FILE_READ_ONLY_VOLUME,          "FILE_READ_ONLY_VOLUME",          "том лише для читання" },
  { FILE_SEQUENTIAL_WRITE_ONCE,     "FILE_SEQUENTIAL_WRITE_ONCE",     "послідовний одноразовий запис" },
  { FILE_SUPPORTS_TRANSACTIONS,     "FILE_SUPPORTS_TRANSACTIONS",     "транзакційні операції з файлами (TxF)" },
  { FILE_SUPPORTS_HARD_LINKS,       "FILE_SUPPORTS_HARD_LINKS",       "жорсткі посилання (hard links)" },
  { FILE_SUPPORTS_EXTENDED_ATTRIBUTES, "FILE_SUPPORTS_EXTENDED_ATTRIBUTES", "розширені атрибути (EA)" },
  { FILE_SUPPORTS_OPEN_BY_FILE_ID,  "FILE_SUPPORTS_OPEN_BY_FILE_ID",  "відкриття файлу за ідентифікатором" },
  { FILE_SUPPORTS_USN_JOURNAL,      "FILE_SUPPORTS_USN_JOURNAL",      "журнал змін NTFS (USN journal)" },
  { FILE_SUPPORTS_BLOCK_REFCOUNTING,"FILE_SUPPORTS_BLOCK_REFCOUNTING","спільне використання блоків (ReFS/dedup)" },
};

/* Список коренів логічних дисків ("C:\") за GetLogicalDriveStrings */
static std::vector<std::wstring> GetRoots() {
  std::vector<std::wstring> aRoots;
  wchar_t wszBuf[512];
  DWORD   cch = GetLogicalDriveStringsW(511, wszBuf);
  if (cch == 0 || cch > 511) return aRoots;
  for (wchar_t *lpwsz = wszBuf; *lpwsz; lpwsz += wcslen(lpwsz) + 1) aRoots.push_back(lpwsz);
  return aRoots;
}

static const char *TypeName(UINT nType) {
  switch (nType) {
    case DRIVE_FIXED:     return "DRIVE_FIXED (жорсткий диск HDD / SSD)";
    case DRIVE_REMOVABLE: return "DRIVE_REMOVABLE (знімний: USB-флешка, SD-карта)";
    case DRIVE_CDROM:     return "DRIVE_CDROM (CD/DVD/Blu-ray)";
    case DRIVE_REMOTE:    return "DRIVE_REMOTE (мережевий диск)";
    case DRIVE_RAMDISK:   return "DRIVE_RAMDISK (RAM-диск)";
    case DRIVE_NO_ROOT_DIR: return "DRIVE_NO_ROOT_DIR (кореневий каталог не існує)";
    default:              return "DRIVE_UNKNOWN (тип визначити неможливо)";
  }
}

/* ---- п.1 ---- */
void ShowLogicalDrives() {
  Title("1. Логічні диски (GetLogicalDrives, GetLogicalDriveStrings)");
  DWORD dwMask = GetLogicalDrives();
  if (dwMask == 0) {
    Out("GetLogicalDrives: помилка (%s)\n", ErrorText(GetLastError()).c_str());
    return;
  }
  std::string szBits;
  for (int iBit = 25; iBit >= 0; iBit--) szBits += (dwMask & (1u << iBit)) ? '1' : '0';
  Out("Бітова маска GetLogicalDrives: 0x%08lX  (Z..A = %s)\n", (unsigned long)dwMask, szBits.c_str());
  Out("\n%-6s %-10s %s\n", "Буква", "Шлях", "Статус доступності");
  Out("------------------------------------------------------------------\n");
  UINT uOldMode = SetErrorMode(SEM_FAILCRITICALERRORS);
  for (const std::wstring &wszRoot : GetRoots()) {
    wchar_t wszLabel[MAX_PATH + 1];
    DWORD   dwSerial, dwMaxLen, dwFlags;
    std::string szStatus;
    if (GetVolumeInformationW(wszRoot.c_str(), wszLabel, MAX_PATH, &dwSerial, &dwMaxLen, &dwFlags, NULL, 0)) {
      szStatus = "доступний (готовий до роботи)";
    } else {
      DWORD dwErr = GetLastError();
      szStatus = (dwErr == ERROR_NOT_READY) ? "не готовий (немає носія / диск не розпізнано)"
               : "недоступний (" + ErrorText(dwErr) + ")";
    }
    Out("%-6c %-10s %s\n", (char)wszRoot[0], WideToUtf8(wszRoot.substr(0, 2)).c_str(), szStatus.c_str());
  }
  SetErrorMode(uOldMode);
}

/* ---- п.2 ---- */
void ShowDriveTypes() {
  Title("2. Типи дисків (GetDriveType)");
  Out("%-6s %s\n", "Диск", "Тип");
  Out("------------------------------------------------------------------\n");
  for (const std::wstring &wszRoot : GetRoots()) {
    Out("%-6s %s\n", WideToUtf8(wszRoot.substr(0, 2)).c_str(), TypeName(GetDriveTypeW(wszRoot.c_str())));
  }
  Out("\nПояснення типів:\n");
  Out("  DRIVE_FIXED      - постійно встановлений носій (HDD, SSD, NVMe): системний диск C:, диски з даними.\n");
  Out("  DRIVE_REMOVABLE  - знімний носій: USB-флешка, SD/microSD-карта, дискета; можна вилучити без вимкнення ПК.\n");
  Out("  DRIVE_CDROM      - оптичний привід CD/DVD/Blu-ray (також ISO, змонтований як віртуальний привід).\n");
  Out("  DRIVE_REMOTE     - мережевий диск (SMB-ресурс, підключений як Z:), дані лежать на іншому комп'ютері.\n");
  Out("  DRIVE_RAMDISK    - диск у оперативній пам'яті: дуже швидкий, але очищується при вимкненні (кеші, тимчасові файли).\n");
  Out("  DRIVE_UNKNOWN    - тип визначити неможливо (драйвер не повідомив тип);\n");
  Out("  DRIVE_NO_ROOT_DIR - вказаний кореневий каталог не існує (невірний шлях).\n");
}

/* ---- п.3 ---- */
void ShowVolumeInfo() {
  Title("3. Файлова система (GetVolumeInformation)");
  UINT uOldMode = SetErrorMode(SEM_FAILCRITICALERRORS);
  for (const std::wstring &wszRoot : GetRoots()) {
    wchar_t wszLabel[MAX_PATH + 1] = L"", wszFs[MAX_PATH + 1] = L"";
    DWORD   dwSerial = 0, dwMaxLen = 0, dwFlags = 0;
    Out("\n--- Диск %s ---\n", WideToUtf8(wszRoot.substr(0, 2)).c_str());
    if (!GetVolumeInformationW(wszRoot.c_str(), wszLabel, MAX_PATH, &dwSerial, &dwMaxLen, &dwFlags, wszFs, MAX_PATH)) {
      Out("  GetVolumeInformation: %s\n", ErrorText(GetLastError()).c_str());
      continue;
    }
    Out("  Мітка тому               : %s\n", wszLabel[0] ? WideToUtf8(wszLabel).c_str() : "(немає)");
    Out("  Серійний номер           : %04lX-%04lX\n", (unsigned long)(dwSerial >> 16), (unsigned long)(dwSerial & 0xFFFF));
    Out("  Макс. довжина імені файлу: %lu символів\n", (unsigned long)dwMaxLen);
    Out("  Файлова система          : %s\n", WideToUtf8(wszFs).c_str());
    Out("  Прапори (0x%08lX):\n", (unsigned long)dwFlags);
    for (const FSFLAG &f : g_aFsFlags) {
      Out("    [%s] %-34s %s\n", (dwFlags & f.dwMask) ? "+" : "-", f.szName, f.szMeaning);
    }
  }
  SetErrorMode(uOldMode);
}

/* ---- п.4 ---- */
void ShowDiskSpace() {
  Title("4. Вільний і зайнятий простір (GetDiskFreeSpaceEx)");
  UINT uOldMode = SetErrorMode(SEM_FAILCRITICALERRORS);
  Out("%-5s %-14s %-14s %-14s %-9s %s\n", "Диск", "Розмір, ГБ", "Вільно, ГБ", "Доступно, ГБ", "Заповн.%", "Шкала");
  Out("--------------------------------------------------------------------------------------\n");
  for (const std::wstring &wszRoot : GetRoots()) {
    ULARGE_INTEGER uAvail, uTotal, uFree;
    if (!GetDiskFreeSpaceExW(wszRoot.c_str(), &uAvail, &uTotal, &uFree)) {
      Out("%-5s недоступний: %s\n", WideToUtf8(wszRoot.substr(0, 2)).c_str(), ErrorText(GetLastError()).c_str());
      continue;
    }
    double dUsedPct = uTotal.QuadPart ? 100.0 * (double)(uTotal.QuadPart - uFree.QuadPart) / (double)uTotal.QuadPart : 0.0;
    std::string szBar(20, '.');
    for (int i = 0; i < (int)(dUsedPct / 5.0); i++) szBar[i] = '#';
    Out("%-5s %-14.2f %-14.2f %-14.2f %-9.1f [%s]\n", WideToUtf8(wszRoot.substr(0, 2)).c_str(),
        (double)uTotal.QuadPart / 1073741824.0, (double)uFree.QuadPart / 1073741824.0,
        (double)uAvail.QuadPart / 1073741824.0, dUsedPct, szBar.c_str());
    Out("      Розмір: %s; вільно: %s; доступно користувачу: %s\n",
        FormatMb(uTotal.QuadPart).c_str(), FormatMb(uFree.QuadPart).c_str(), FormatMb(uAvail.QuadPart).c_str());
    Out("      Зайнято: %s (%.1f %%)\n", FormatSize(uTotal.QuadPart - uFree.QuadPart).c_str(), dUsedPct);
  }
  Out("\nПримітка: «доступно» (lpFreeBytesAvailable) може бути меншим за «вільно» при дискових квотах користувача.\n");
  SetErrorMode(uOldMode);
}

/* ---- дод. C: SSD чи HDD ---- */
struct SEEKQUERY { DWORD dwPropertyId; DWORD dwQueryType; BYTE abAdditional[1]; };
struct SEEKDESC  { DWORD dwVersion; DWORD dwSize; BOOLEAN bIncursSeekPenalty; };

void ShowMediaKind() {
  Title("C. Тип носія: SSD чи HDD (DeviceIoControl, StorageDeviceSeekPenaltyProperty)");
  Out("Принцип: SSD не має механічної головки, тому IncursSeekPenalty = FALSE; у HDD - TRUE.\n\n");
  for (const std::wstring &wszRoot : GetRoots()) {
    if (GetDriveTypeW(wszRoot.c_str()) != DRIVE_FIXED) continue;
    std::wstring wszPath = L"\\\\.\\" + wszRoot.substr(0, 2);
    HANDLE hVol = CreateFileW(wszPath.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (hVol == INVALID_HANDLE_VALUE) {
      Out("%-4s не вдалося відкрити том: %s\n", WideToUtf8(wszRoot.substr(0, 2)).c_str(), ErrorText(GetLastError()).c_str());
      continue;
    }
    SEEKQUERY q = { 7 /* StorageDeviceSeekPenaltyProperty */, 0 /* PropertyStandardQuery */, { 0 } };
    SEEKDESC  d = { 0, 0, FALSE };
    DWORD     dwRet = 0;
    if (DeviceIoControl(hVol, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), &d, sizeof(d), &dwRet, NULL) && dwRet >= sizeof(SEEKDESC)) {
      Out("%-4s %s\n", WideToUtf8(wszRoot.substr(0, 2)).c_str(),
          d.bIncursSeekPenalty ? "HDD (є затримка на позиціонування головки)" : "SSD / флеш (без затримки позиціонування)");
    } else {
      Out("%-4s тип визначити не вдалося: %s\n", WideToUtf8(wszRoot.substr(0, 2)).c_str(), ErrorText(GetLastError()).c_str());
    }
    CloseHandle(hVol);
  }
}

/* ---- дод. D: томи, GUID, точки монтування ---- */
void ShowVolumes() {
  Title("D. Томи, GUID та точки монтування (FindFirstVolume, GetVolumePathNamesForVolumeName)");
  wchar_t wszVol[MAX_PATH + 1];
  HANDLE  hFind = FindFirstVolumeW(wszVol, MAX_PATH);
  if (hFind == INVALID_HANDLE_VALUE) {
    Out("FindFirstVolume: %s\n", ErrorText(GetLastError()).c_str());
    return;
  }
  int nIndex = 0;
  do {
    wchar_t wszNames[2048] = L"";
    DWORD   cchRet = 0;
    Out("\nТом %d: %s\n", ++nIndex, WideToUtf8(wszVol).c_str());
    if (GetVolumePathNamesForVolumeNameW(wszVol, wszNames, 2047, &cchRet) && wszNames[0]) {
      for (wchar_t *lpwsz = wszNames; *lpwsz; lpwsz += wcslen(lpwsz) + 1) Out("   точка монтування: %s\n", WideToUtf8(lpwsz).c_str());
    } else {
      Out("   точок монтування немає (том без букви диска)\n");
    }
    wchar_t wszDev[MAX_PATH + 1] = L"";
    std::wstring wszName = wszVol;
    if (wszName.size() > 4) {
      wszName = wszName.substr(4, wszName.size() - 5);           /* Volume{GUID} без \\?\ та \ */
      if (QueryDosDeviceW(wszName.c_str(), wszDev, MAX_PATH)) Out("   пристрій NT: %s\n", WideToUtf8(wszDev).c_str());
    }
  } while (FindNextVolumeW(hFind, wszVol, MAX_PATH));
  FindVolumeClose(hFind);
}

/* Кінець файлу DiskInfo.cpp */
