/*
 * Файл:        UserInfo.cpp
 * Призначення: розділи 6 і 7 - ім'я комп'ютера (NetBIOS/DNS), ім'я користувача,
 *              SID (LookupAccountName), групи безпеки (GetTokenInformation), права адміністратора/UAC.
 * Автор:       Грицай Д.В.
 */
#include "UserInfo.h"
#include <sddl.h>
#include <vector>

void ShowComputerName() {
  Title("6. Ім'я комп'ютера (GetComputerName, GetComputerNameEx)");
  wchar_t wszName[MAX_COMPUTERNAME_LENGTH + 1];
  DWORD   cchName = MAX_COMPUTERNAME_LENGTH + 1;
  if (GetComputerNameW(wszName, &cchName)) Out("GetComputerName (NetBIOS-ім'я): %s\n", WideToUtf8(wszName).c_str());
  else Out("GetComputerName: %s\n", ErrorText(GetLastError()).c_str());

  struct { COMPUTER_NAME_FORMAT nFormat; const char *szName; const char *szMeaning; } aFmt[] = {
    { ComputerNameNetBIOS,                   "ComputerNameNetBIOS",                   "NetBIOS-ім'я (до 15 символів)" },
    { ComputerNameDnsHostname,               "ComputerNameDnsHostname",               "DNS-ім'я хоста (без домену)" },
    { ComputerNameDnsDomain,                 "ComputerNameDnsDomain",                 "DNS-домен" },
    { ComputerNameDnsFullyQualified,         "ComputerNameDnsFullyQualified",         "повне DNS-ім'я (FQDN)" },
    { ComputerNamePhysicalNetBIOS,           "ComputerNamePhysicalNetBIOS",           "фізичне NetBIOS-ім'я вузла кластера" },
    { ComputerNamePhysicalDnsHostname,       "ComputerNamePhysicalDnsHostname",       "фізичне DNS-ім'я вузла" },
    { ComputerNamePhysicalDnsDomain,         "ComputerNamePhysicalDnsDomain",         "фізичний DNS-домен" },
    { ComputerNamePhysicalDnsFullyQualified, "ComputerNamePhysicalDnsFullyQualified", "фізичне повне DNS-ім'я" },
  };
  Out("\nGetComputerNameEx для всіх типів імен:\n");
  for (auto &f : aFmt) {
    wchar_t wszBuf[256] = L"";
    DWORD   cch = 256;
    if (GetComputerNameExW(f.nFormat, wszBuf, &cch)) {
      Out("  %-40s = %-24s (%s)\n", f.szName, wszBuf[0] ? WideToUtf8(wszBuf).c_str() : "<порожньо>", f.szMeaning);
    } else {
      Out("  %-40s = <помилка: %s>\n", f.szName, ErrorText(GetLastError()).c_str());
    }
  }
}

static std::string AccountOfSid(PSID lpSid) {
  wchar_t wszName[256], wszDomain[256];
  DWORD   cchName = 256, cchDomain = 256;
  SID_NAME_USE nUse;
  if (LookupAccountSidW(NULL, lpSid, wszName, &cchName, wszDomain, &cchDomain, &nUse)) {
    return (wszDomain[0] ? WideToUtf8(wszDomain) + "\\" : std::string()) + WideToUtf8(wszName);
  }
  return "<невідомо>";
}

void ShowUserInfo() {
  Title("7. Поточний користувач (GetUserName, LookupAccountName, токен доступу)");
  wchar_t wszUser[256 + 1];
  DWORD   cchUser = 256 + 1;
  if (GetUserNameW(wszUser, &cchUser)) Out("GetUserNameW : %s\n", WideToUtf8(wszUser).c_str());
  else { Out("GetUserNameW : %s\n", ErrorText(GetLastError()).c_str()); return; }
  char  szUserA[256 + 1];
  DWORD cbUserA = 256 + 1;
  if (GetUserNameA(szUserA, &cbUserA)) Out("GetUserNameA : %s (ANSI-версія)\n", szUserA);

  /* SID користувача за іменем (LookupAccountName) */
  BYTE         abSid[SECURITY_MAX_SID_SIZE];
  DWORD        cbSid = sizeof(abSid), cchDom = 256;
  wchar_t      wszDom[256];
  SID_NAME_USE nUse;
  if (LookupAccountNameW(NULL, wszUser, abSid, &cbSid, wszDom, &cchDom, &nUse)) {
    LPWSTR wszSid = NULL;
    if (ConvertSidToStringSidW(abSid, &wszSid)) {
      Out("SID (LookupAccountName): %s  (домен/комп'ютер: %s)\n", WideToUtf8(wszSid).c_str(), WideToUtf8(wszDom).c_str());
      LocalFree(wszSid);
    }
  } else {
    Out("LookupAccountName: %s\n", ErrorText(GetLastError()).c_str());
  }

  HANDLE hToken = NULL;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
    Out("OpenProcessToken: %s\n", ErrorText(GetLastError()).c_str());
    return;
  }
  /* Групи безпеки токена */
  DWORD cbNeed = 0;
  GetTokenInformation(hToken, TokenGroups, NULL, 0, &cbNeed);
  if (cbNeed) {
    std::vector<BYTE> abBuf(cbNeed);
    TOKEN_GROUPS *lpGroups = (TOKEN_GROUPS *)abBuf.data();
    if (GetTokenInformation(hToken, TokenGroups, lpGroups, cbNeed, &cbNeed)) {
      Out("\nГрупи безпеки (%lu):\n", (unsigned long)lpGroups->GroupCount);
      for (DWORD i = 0; i < lpGroups->GroupCount; i++) {
        const char *szKind = (lpGroups->Groups[i].Attributes & SE_GROUP_USE_FOR_DENY_ONLY) ? " [лише заборона]"
                           : (lpGroups->Groups[i].Attributes & SE_GROUP_ENABLED) ? "" : " [вимкнена]";
        Out("  - %s%s\n", AccountOfSid(lpGroups->Groups[i].Sid).c_str(), szKind);
      }
    }
  }
  /* Права адміністратора та UAC */
  BYTE  abAdmin[SECURITY_MAX_SID_SIZE];
  DWORD cbAdmin = sizeof(abAdmin);
  BOOL  bIsAdmin = FALSE;
  if (CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, abAdmin, &cbAdmin)) CheckTokenMembership(NULL, abAdmin, &bIsAdmin);
  TOKEN_ELEVATION te = { 0 };
  DWORD cbEl = 0;
  BOOL  bHaveElevation = GetTokenInformation(hToken, TokenElevation, &te, sizeof(te), &cbEl);
  Out("\nЧлен групи «Адміністратори»        : %s\n", bIsAdmin ? "так" : "ні");
  if (bHaveElevation) Out("Процес запущено з підвищенням (UAC): %s\n", te.TokenIsElevated ? "так (адміністратор)" : "ні (стандартні права)");
  CloseHandle(hToken);

  DWORD dwLua = 0, dwPrompt = 0, cbVal = sizeof(DWORD);
  if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"EnableLUA", RRF_RT_REG_DWORD, NULL, &dwLua, &cbVal) == ERROR_SUCCESS) {
    cbVal = sizeof(DWORD);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"ConsentPromptBehaviorAdmin", RRF_RT_REG_DWORD, NULL, &dwPrompt, &cbVal);
    const char *szLevel = !dwLua ? "UAC вимкнено"
                        : dwPrompt == 0 ? "підвищення без запиту"
                        : dwPrompt == 1 ? "запит облікових даних (безпечний робочий стіл)"
                        : dwPrompt == 2 ? "запит згоди (безпечний робочий стіл)"
                        : dwPrompt == 3 ? "запит облікових даних"
                        : dwPrompt == 4 ? "запит згоди"
                        : dwPrompt == 5 ? "запит згоди для не-Windows програм (за замовчуванням)" : "невідомо";
    Out("Рівень UAC (реєстр)                : EnableLUA=%lu, ConsentPromptBehaviorAdmin=%lu - %s\n", (unsigned long)dwLua, (unsigned long)dwPrompt, szLevel);
  } else {
    Out("Рівень UAC (реєстр)                : відомості недоступні\n");
  }
}

/* Кінець файлу UserInfo.cpp */
