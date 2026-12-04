/*
 * Файл:        TaskCache.cpp
 * Призначення: читання завдань планувальника з реєстру: HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\
 *              Schedule\TaskCache\Tasks та аналогічного ключа HKEY_USERS\<SID>. Для кожного завдання:
 *              ID (GUID), шлях/ім'я (з гілки Tree), опис, автор, виконуваний файл і аргументи (двійкове
 *              значення Actions), тригер (категорія за гілками Boot/Logon/Plain/Maintenance та
 *              двійкове значення Triggers).
 * Автор:       Грицай Д.В.
 */
#include "TaskCache.h"
#include <sddl.h>
#include <shlwapi.h>
#include <map>

#define TASKCACHE_SUB L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Schedule\\TaskCache"

struct ACTION {
  USHORT       wType;     /* 0x6666 - запуск програми (Exec) */
  std::wstring wszCommand, wszArgs, wszWorkDir;
};

/* SID поточного користувача: OpenProcessToken + GetTokenInformation(TokenUser) + ConvertSidToStringSid */
static std::wstring CurrentUserSid() {
  HANDLE hToken = NULL;
  std::wstring wszSid;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) return wszSid;
  DWORD cb = 0;
  GetTokenInformation(hToken, TokenUser, NULL, 0, &cb);
  if (cb) {
    std::vector<BYTE> abBuf(cb);
    if (GetTokenInformation(hToken, TokenUser, abBuf.data(), cb, &cb)) {
      LPWSTR lpwszSid = NULL;
      if (ConvertSidToStringSidW(((TOKEN_USER *)abBuf.data())->User.Sid, &lpwszSid)) { wszSid = lpwszSid; LocalFree(lpwszSid); }
    }
  }
  CloseHandle(hToken);
  return wszSid;
}

/* Читає рядок із довжиною-префіксом: DWORD (довжина в БАЙТАХ) + UTF-16. false при некоректних даних */
static bool ReadLenString(const std::vector<BYTE> &ab, size_t &iPos, std::wstring &wszOut) {
  if (iPos + 4 > ab.size()) return false;
  DWORD cb = *(const DWORD *)(ab.data() + iPos);
  if ((cb & 1) || iPos + 4 + cb > ab.size() || cb > 4096) return false;
  wszOut.assign((const wchar_t *)(ab.data() + iPos + 4), cb / 2);
  while (!wszOut.empty() && wszOut.back() == L'\0') wszOut.pop_back();
  iPos += 4 + cb;
  return true;
}

/* Розбір значення Actions: версія(WORD), рядок-автор, далі записи дій: тип(WORD) + Id + команда + аргументи + робочий каталог */
static std::vector<ACTION> ParseActions(const std::vector<BYTE> &ab, bool &bStructured) {
  std::vector<ACTION> aActions;
  bStructured = false;
  size_t iPos = 2;
  std::wstring wszCtx;
  if (ab.size() < 8 || !ReadLenString(ab, iPos, wszCtx)) return aActions;
  while (iPos + 2 <= ab.size()) {
    USHORT wType = *(const USHORT *)(ab.data() + iPos);
    if (wType != 0x6666) break;                              /* інші типи (COM, e-mail, повідомлення) не розбираються */
    iPos += 2;
    ACTION a;
    a.wType = wType;
    std::wstring wszId;
    if (!ReadLenString(ab, iPos, wszId) || !ReadLenString(ab, iPos, a.wszCommand) ||
        !ReadLenString(ab, iPos, a.wszArgs) || !ReadLenString(ab, iPos, a.wszWorkDir)) break;
    aActions.push_back(a);
    bStructured = true;
    if (iPos + 2 <= ab.size()) iPos += 2;                    /* прапорці наприкінці запису */
  }
  return aActions;
}

/* Запасний варіант: усі друковані UTF-16 рядки довжиною ≥ 3 символи */
static std::wstring ScanStrings(const std::vector<BYTE> &ab) {
  std::wstring wszOut, wszCur;
  for (size_t i = 0; i + 1 < ab.size(); i += 2) {
    wchar_t ch = *(const wchar_t *)(ab.data() + i);
    if (ch >= 0x20 && ch < 0xFFFF && ch != 0x7F) wszCur += ch;
    else { if (wszCur.size() >= 3) wszOut += (wszOut.empty() ? L"" : L" | ") + wszCur; wszCur.clear(); }
  }
  if (wszCur.size() >= 3) wszOut += (wszOut.empty() ? L"" : L" | ") + wszCur;
  return wszOut;
}

/* Рядки виду "@%SystemRoot%\system32\file.dll,-100" - ресурсні: розкриваються SHLoadIndirectString */
static std::wstring ResolveResource(const std::wstring &wszText) {
  if (wszText.empty() || wszText[0] != L'@') return wszText;
  wchar_t wszOut[512];
  if (SUCCEEDED(SHLoadIndirectString(wszText.c_str(), wszOut, 512, NULL))) return wszOut;
  return wszText;
}

/* Gілка Tree: відповідність GUID -> шлях завдання (\Microsoft\Windows\...) */
static void BuildTreeMap(HKEY hKey, const std::wstring &wszPrefix, std::map<std::wstring, std::wstring> &mapIds) {
  for (const std::wstring &wszName : EnumSubKeys(hKey)) {
    HKEY hSub;
    if (RegOpenKeyExW(hKey, wszName.c_str(), 0, KEY_READ, &hSub) != ERROR_SUCCESS) continue;
    std::wstring wszPath = wszPrefix + L"\\" + wszName;
    std::wstring wszId = ReadString(hSub, L"Id");
    if (!wszId.empty()) mapIds[wszId] = wszPath;
    BuildTreeMap(hSub, wszPath, mapIds);
    RegCloseKey(hSub);
  }
}

static bool KeyExists(HKEY hRoot, const std::wstring &wszSub) {
  HKEY hKey;
  if (RegOpenKeyExW(hRoot, wszSub.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
  RegCloseKey(hKey);
  return true;
}

static int ListOneHive(HKEY hRoot, const std::wstring &wszPrefix, const char *szTitle) {
  Out("\n--- %s ---\n", szTitle);
  std::wstring wszBase = wszPrefix + TASKCACHE_SUB;
  HKEY hTasks;
  LONG lRes = OpenKey(hRoot, wszBase + L"\\Tasks", KEY_READ, hTasks);
  if (lRes != ERROR_SUCCESS) {
    Out("Ключ %s\\%s\\Tasks недоступний: %s\n", W8(std::wstring(RootName(hRoot))), W8(wszBase), ErrorText((DWORD)lRes).c_str());
    return 0;
  }
  std::map<std::wstring, std::wstring> mapIds;
  HKEY hTree;
  if (OpenKey(hRoot, wszBase + L"\\Tree", KEY_READ, hTree) == ERROR_SUCCESS) { BuildTreeMap(hTree, L"", mapIds); RegCloseKey(hTree); }

  int nCount = 0;
  for (const std::wstring &wszGuid : EnumSubKeys(hTasks)) {
    HKEY hTask;
    if (RegOpenKeyExW(hTasks, wszGuid.c_str(), 0, KEY_READ, &hTask) != ERROR_SUCCESS) continue;
    nCount++;
    std::wstring wszPath = ReadString(hTask, L"Path");
    if (wszPath.empty()) wszPath = mapIds.count(wszGuid) ? mapIds[wszGuid] : ReadString(hTask, L"URI");
    Out("\n[%d] ID завдання : %s\n", nCount, W8(wszGuid));
    Out("    Назва/шлях   : %s\n", wszPath.empty() ? "(невідомо)" : W8(wszPath));
    std::wstring wszDesc = ResolveResource(ReadString(hTask, L"Description"));
    Out("    Опис         : %s\n", wszDesc.empty() ? "(немає)" : W8(wszDesc));
    std::wstring wszAuthor = ResolveResource(ReadString(hTask, L"Author"));
    if (!wszAuthor.empty()) Out("    Автор        : %s\n", W8(wszAuthor));
    std::wstring wszDate = ReadString(hTask, L"Date");
    if (!wszDate.empty()) Out("    Створено     : %s\n", W8(wszDate));

    VALUEENTRY ve;
    if (ReadValue(hTask, L"Actions", ve) && ve.dwType == REG_BINARY) {
      bool bOk = false;
      std::vector<ACTION> aActions = ParseActions(ve.abData, bOk);
      if (bOk) {
        for (const ACTION &a : aActions) {
          Out("    Виконуваний  : %s\n", W8(a.wszCommand));
          if (!a.wszArgs.empty())    Out("    Аргументи    : %s\n", W8(a.wszArgs));
          if (!a.wszWorkDir.empty()) Out("    Робочий кат. : %s\n", W8(a.wszWorkDir));
        }
      } else {
        std::wstring wszScan = ScanStrings(ve.abData);
        Out("    Дії (рядки з двійкового значення Actions): %s\n", wszScan.empty() ? "(немає)" : W8(wszScan));
      }
    } else {
      Out("    Виконуваний  : (значення Actions відсутнє)\n");
    }

    /* Тригер: категорія за наявністю GUID у гілках Boot / Logon / Plain / Maintenance + двійкове значення Triggers */
    std::string szTrig;
    const wchar_t *awszCats[] = { L"Boot", L"Logon", L"Plain", L"Maintenance" };
    const char    *aszCats[]  = { "при завантаженні системи (Boot)", "при вході користувача (Logon)", "за розкладом або подією (Plain)", "обслуговування (Maintenance)" };
    for (int i = 0; i < 4; i++) {
      if (KeyExists(hRoot, wszBase + L"\\" + awszCats[i] + L"\\" + wszGuid)) szTrig += std::string(szTrig.empty() ? "" : "; ") + aszCats[i];
    }
    if (ReadValue(hTask, L"Triggers", ve)) {
      char szHex[64] = "";
      for (size_t i = 0; i < ve.abData.size() && i < 8; i++) snprintf(szHex + strlen(szHex), 8, "%02X ", ve.abData[i]);
      szTrig += std::string(szTrig.empty() ? "" : "; ") + "двійкове Triggers: " + std::to_string(ve.abData.size()) + " байт (" + szHex + "...)";
    }
    Out("    Тригер       : %s\n", szTrig.empty() ? "(не задано)" : szTrig.c_str());
    RegCloseKey(hTask);
  }
  RegCloseKey(hTasks);
  Out("\nУсього завдань у цьому розділі: %d\n", nCount);
  return nCount;
}

int ListScheduledTasks() {
  Title("Планувальник задач: завдання з реєстру (Schedule\\TaskCache\\Tasks)");
  std::wstring wszSid = CurrentUserSid();
  Out("SID поточного користувача (OpenProcessToken + GetTokenInformation): %s\n", wszSid.empty() ? "(не визначено)" : W8(wszSid));
  int nTotal = ListOneHive(HKEY_LOCAL_MACHINE, L"", "Завдання для всіх користувачів: HKEY_LOCAL_MACHINE");
  if (!wszSid.empty()) {
    nTotal += ListOneHive(HKEY_USERS, wszSid + L"\\", ("Завдання поточного користувача: HKEY_USERS\\" + WideToUtf8(wszSid)).c_str());
  }
  Out("\nЗагалом завдань: %d\n", nTotal);
  return nTotal;
}

/* Кінець файлу TaskCache.cpp */
