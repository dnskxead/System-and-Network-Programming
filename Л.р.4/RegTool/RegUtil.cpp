/*
 * Файл:        RegUtil.cpp
 * Призначення: реалізація спільних функцій роботи з реєстром (RegOpenKeyEx, RegEnumKeyEx,
 *              RegEnumValue, RegQueryValueEx, RegCloseKey у викликаючому коді).
 * Автор:       Грицай Д.В.
 */
#include "RegUtil.h"
#include <cwctype>

struct ROOTDEF { const wchar_t *wszShort; const wchar_t *wszLong; HKEY hKey; };
static const ROOTDEF g_aRoots[] = {
  { L"HKLM", L"HKEY_LOCAL_MACHINE",  HKEY_LOCAL_MACHINE },
  { L"HKCU", L"HKEY_CURRENT_USER",   HKEY_CURRENT_USER },
  { L"HKCR", L"HKEY_CLASSES_ROOT",   HKEY_CLASSES_ROOT },
  { L"HKU",  L"HKEY_USERS",          HKEY_USERS },
  { L"HKCC", L"HKEY_CURRENT_CONFIG", HKEY_CURRENT_CONFIG },
};

bool ParseKeyPath(const std::wstring &wszFull, HKEY &hRoot, std::wstring &wszSub, std::wstring &wszRootName) {
  size_t nSlash = wszFull.find(L'\\');
  std::wstring wszHead = wszFull.substr(0, nSlash);
  for (wchar_t &ch : wszHead) ch = (wchar_t)towupper(ch);
  for (const ROOTDEF &r : g_aRoots) {
    if (wszHead == r.wszShort || wszHead == r.wszLong) {
      hRoot = r.hKey;
      wszRootName = r.wszLong;
      wszSub = (nSlash == std::wstring::npos) ? L"" : wszFull.substr(nSlash + 1);
      while (!wszSub.empty() && wszSub.back() == L'\\') wszSub.pop_back();
      return true;
    }
  }
  return false;
}

const wchar_t *RootName(HKEY hRoot) {
  for (const ROOTDEF &r : g_aRoots) if (r.hKey == hRoot) return r.wszLong;
  return L"?";
}

const char *TypeName(DWORD dwType) {
  switch (dwType) {
    case REG_NONE:                       return "REG_NONE";
    case REG_SZ:                         return "REG_SZ";
    case REG_EXPAND_SZ:                  return "REG_EXPAND_SZ";
    case REG_BINARY:                     return "REG_BINARY";
    case REG_DWORD:                      return "REG_DWORD";
    case REG_DWORD_BIG_ENDIAN:           return "REG_DWORD_BIG_ENDIAN";
    case REG_LINK:                       return "REG_LINK";
    case REG_MULTI_SZ:                   return "REG_MULTI_SZ";
    case REG_RESOURCE_LIST:              return "REG_RESOURCE_LIST";
    case REG_FULL_RESOURCE_DESCRIPTOR:   return "REG_FULL_RESOURCE_DESCRIPTOR";
    case REG_RESOURCE_REQUIREMENTS_LIST: return "REG_RESOURCE_REQUIREMENTS_LIST";
    case REG_QWORD:                      return "REG_QWORD";
    default:                             return "REG_?";
  }
}

LONG OpenKey(HKEY hRoot, const std::wstring &wszSub, REGSAM dwAccess, HKEY &hKey) {
  hKey = NULL;
  return RegOpenKeyExW(hRoot, wszSub.c_str(), 0, dwAccess, &hKey);
}

std::vector<std::wstring> EnumSubKeys(HKEY hKey) {
  std::vector<std::wstring> aNames;
  DWORD cMaxName = 0;
  if (RegQueryInfoKeyW(hKey, NULL, NULL, NULL, NULL, &cMaxName, NULL, NULL, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) return aNames;
  std::vector<wchar_t> awszBuf(cMaxName + 2);
  for (DWORD iIndex = 0;; iIndex++) {
    DWORD cch = cMaxName + 1;
    LONG lRes = RegEnumKeyExW(hKey, iIndex, awszBuf.data(), &cch, NULL, NULL, NULL, NULL);
    if (lRes == ERROR_NO_MORE_ITEMS) break;
    if (lRes != ERROR_SUCCESS) continue;
    aNames.push_back(std::wstring(awszBuf.data(), cch));
  }
  return aNames;
}

std::vector<VALUEENTRY> EnumValues(HKEY hKey) {
  std::vector<VALUEENTRY> aValues;
  DWORD cMaxName = 0, cbMaxData = 0;
  if (RegQueryInfoKeyW(hKey, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &cMaxName, &cbMaxData, NULL, NULL) != ERROR_SUCCESS) return aValues;
  std::vector<wchar_t> awszName(cMaxName + 2);
  std::vector<BYTE>    abData(cbMaxData + 2);
  for (DWORD iIndex = 0;; iIndex++) {
    DWORD cchName = cMaxName + 1, cbData = cbMaxData + 1, dwType = 0;
    LONG lRes = RegEnumValueW(hKey, iIndex, awszName.data(), &cchName, NULL, &dwType, abData.data(), &cbData);
    if (lRes == ERROR_NO_MORE_ITEMS) break;
    if (lRes != ERROR_SUCCESS) continue;
    VALUEENTRY ve;
    ve.wszName.assign(awszName.data(), cchName);
    ve.dwType = dwType;
    ve.abData.assign(abData.begin(), abData.begin() + cbData);
    aValues.push_back(ve);
  }
  return aValues;
}

bool ReadValue(HKEY hKey, const std::wstring &wszName, VALUEENTRY &ve) {
  DWORD dwType = 0, cbData = 0;
  if (RegQueryValueExW(hKey, wszName.c_str(), NULL, &dwType, NULL, &cbData) != ERROR_SUCCESS) return false;
  ve.wszName = wszName;
  ve.dwType = dwType;
  ve.abData.assign(cbData + 2, 0);
  if (RegQueryValueExW(hKey, wszName.c_str(), NULL, &dwType, ve.abData.data(), &cbData) != ERROR_SUCCESS) return false;
  ve.abData.resize(cbData);
  return true;
}

std::wstring DataToString(const VALUEENTRY &ve) {
  wchar_t wszTmp[64];
  const BYTE *lpb = ve.abData.data();
  size_t cb = ve.abData.size();
  switch (ve.dwType) {
    case REG_SZ:
    case REG_EXPAND_SZ:
    case REG_LINK: {
      std::wstring wsz((const wchar_t *)lpb, cb / 2);
      while (!wsz.empty() && wsz.back() == L'\0') wsz.pop_back();
      return wsz;
    }
    case REG_MULTI_SZ: {
      std::wstring wszOut;
      const wchar_t *lpwsz = (const wchar_t *)lpb;
      size_t cch = cb / 2, iPos = 0;
      while (iPos < cch && lpwsz[iPos]) {
        if (!wszOut.empty()) wszOut += L" | ";
        wszOut += lpwsz + iPos;
        iPos += wcslen(lpwsz + iPos) + 1;
      }
      return wszOut;
    }
    case REG_DWORD:
      if (cb >= 4) { swprintf(wszTmp, 64, L"0x%08lX (%lu)", (unsigned long)*(const DWORD *)lpb, (unsigned long)*(const DWORD *)lpb); return wszTmp; }
      break;
    case REG_QWORD:
      if (cb >= 8) { swprintf(wszTmp, 64, L"0x%016llX (%llu)", *(const unsigned long long *)lpb, *(const unsigned long long *)lpb); return wszTmp; }
      break;
    default: break;
  }
  std::wstring wszHex;
  for (size_t i = 0; i < cb && i < 32; i++) { swprintf(wszTmp, 64, L"%02X ", lpb[i]); wszHex += wszTmp; }
  if (cb > 32) wszHex += L"...";
  swprintf(wszTmp, 64, L" (%u байт)", (unsigned)cb);
  return wszHex + wszTmp;
}

std::wstring ReadString(HKEY hKey, const wchar_t *wszName) {
  VALUEENTRY ve;
  if (!ReadValue(hKey, wszName, ve)) return L"";
  if (ve.dwType != REG_SZ && ve.dwType != REG_EXPAND_SZ) return L"";
  return DataToString(ve);
}

/* Кінець файлу RegUtil.cpp */
