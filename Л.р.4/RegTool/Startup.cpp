/*
 * Файл:        Startup.cpp
 * Призначення: розділи 4-6 завдання: читання ключів автозавантаження через RegOpenKeyEx/RegEnumValue/
 *              RegCloseKey; додавання запису в HKCU\...\Run через RegSetValueEx; перевірка.
 * Автор:       Грицай Д.В.
 */
#include "Startup.h"

#define RUN_KEY     L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"

struct STARTKEY {
  HKEY         hRoot;
  const wchar_t *wszSub;
  const wchar_t *wszSource;   /* HKLM або HKCU */
};

static const STARTKEY g_aKeys[] = {
  { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",          L"HKLM" },
  { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce",      L"HKLM" },
  { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunServices",  L"HKLM" },
  { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunServicesOnce", L"HKLM" },
  { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer\\Run", L"HKLM" },
  { HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",          L"HKCU" },
  { HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce",      L"HKCU" },
  { HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer\\Run", L"HKCU" },
};

int ListStartup() {
  Title("Автозавантаження (RegOpenKeyEx / RegEnumValue / RegCloseKey)");
  Out("%-3s %-6s %-24s %-s\n", "№", "Джерело", "Ім'я параметра", "Шлях до програми");
  Out("------------------------------------------------------------------------------------------\n");
  int nCount = 0;
  /* HKLM читається у двох представленнях реєстру (64-бітному та 32-бітному, WOW6432Node) */
  const REGSAM aViews[] = { KEY_WOW64_64KEY, KEY_WOW64_32KEY };
  for (const STARTKEY &k : g_aKeys) {
    for (int iView = 0; iView < (k.hRoot == HKEY_LOCAL_MACHINE ? 2 : 1); iView++) {
      HKEY hKey;
      LONG lRes = OpenKey(k.hRoot, k.wszSub, KEY_READ | (k.hRoot == HKEY_LOCAL_MACHINE ? aViews[iView] : 0), hKey);
      std::wstring wszShort = k.wszSource;
      if (k.hRoot == HKEY_LOCAL_MACHINE) wszShort += iView ? L" [32-біт]" : L" [64-біт]";
      std::wstring wszKeyName = wcsstr(k.wszSub, L"Policies") ? L"Policies\\Explorer\\Run" : wcsrchr(k.wszSub, L'\\') + 1;
      if (lRes != ERROR_SUCCESS) {
        Out("    %-12s ключ \"%s\": немає (%s)\n", W8(wszShort), W8(wszKeyName), ErrorText((DWORD)lRes).c_str());
        continue;
      }
      std::vector<VALUEENTRY> aValues = EnumValues(hKey);
      RegCloseKey(hKey);
      if (aValues.empty()) {
        Out("    %-12s ключ \"%s\": порожній\n", W8(wszShort), W8(wszKeyName));
        continue;
      }
      for (const VALUEENTRY &ve : aValues) {
        std::wstring wszData = DataToString(ve);
        if (ve.dwType == REG_EXPAND_SZ) {                 /* розкрити %SystemRoot% тощо */
          wchar_t wszExp[2048];
          if (ExpandEnvironmentStringsW(wszData.c_str(), wszExp, 2047)) wszData = wszExp;
        }
        Out("%-3d %-12s %-24s %s    [%s]\n", ++nCount, W8(wszShort), ve.wszName.empty() ? "(за замовчуванням)" : W8(ve.wszName), W8(wszData), W8(wszKeyName));
      }
    }
  }
  Out("------------------------------------------------------------------------------------------\n");
  Out("Усього записів: %d\n", nCount);
  return nCount;
}

bool AddStartup(const std::wstring &wszName, const std::wstring &wszPath) {
  HKEY  hKey = NULL;
  DWORD dwDisp = 0;
  LONG  lRes = RegCreateKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &hKey, &dwDisp);
  if (lRes != ERROR_SUCCESS) {
    Out("RegCreateKeyEx(HKCU\\...\\Run): %s\n", ErrorText((DWORD)lRes).c_str());
    return false;
  }
  Out("RegCreateKeyEx: ключ HKCU\\%s %s\n", W8(std::wstring(RUN_KEY)), dwDisp == REG_CREATED_NEW_KEY ? "створено" : "уже існував (відкрито)");
  /* дані REG_SZ передаються разом із кінцевим нулем: (довжина + 1) * sizeof(wchar_t) */
  lRes = RegSetValueExW(hKey, wszName.c_str(), 0, REG_SZ, (const BYTE *)wszPath.c_str(), (DWORD)((wszPath.size() + 1) * sizeof(wchar_t)));
  RegCloseKey(hKey);
  if (lRes != ERROR_SUCCESS) {
    Out("RegSetValueEx(\"%s\"): %s\n", W8(wszName), ErrorText((DWORD)lRes).c_str());
    return false;
  }
  Out("RegSetValueEx: записано \"%s\" (REG_SZ) = %s\n", W8(wszName), W8(wszPath));
  return true;
}

bool RemoveStartup(const std::wstring &wszName) {
  HKEY hKey;
  LONG lRes = OpenKey(HKEY_CURRENT_USER, RUN_KEY, KEY_SET_VALUE, hKey);
  if (lRes != ERROR_SUCCESS) { Out("RegOpenKeyEx: %s\n", ErrorText((DWORD)lRes).c_str()); return false; }
  lRes = RegDeleteValueW(hKey, wszName.c_str());
  RegCloseKey(hKey);
  if (lRes != ERROR_SUCCESS) { Out("RegDeleteValue(\"%s\"): %s\n", W8(wszName), ErrorText((DWORD)lRes).c_str()); return false; }
  Out("RegDeleteValue: параметр \"%s\" видалено\n", W8(wszName));
  return true;
}

bool VerifyStartup(const std::wstring &wszName, const std::wstring &wszPath) {
  HKEY hKey;
  LONG lRes = OpenKey(HKEY_CURRENT_USER, RUN_KEY, KEY_QUERY_VALUE, hKey);
  if (lRes != ERROR_SUCCESS) { Out("Перевірка: ключ не відкрито (%s)\n", ErrorText((DWORD)lRes).c_str()); return false; }
  VALUEENTRY ve;
  bool bFound = ReadValue(hKey, wszName, ve);
  RegCloseKey(hKey);
  if (!bFound) { Out("Перевірка: запис \"%s\" НЕ знайдено\n", W8(wszName)); return false; }
  std::wstring wszData = DataToString(ve);
  bool bSame = (wszData == wszPath) && ve.dwType == REG_SZ;
  Out("Перевірка (RegQueryValueEx):\n   запис присутній   : так\n   тип               : %s\n   значення          : %s\n   збігається з вхідним шляхом: %s\n",
      TypeName(ve.dwType), W8(wszData), bSame ? "так" : "НІ");
  return bSame;
}

/* Кінець файлу Startup.cpp */
