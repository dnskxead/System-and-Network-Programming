/*
 * Файл:        Startup.h
 * Призначення: перелік програм автозавантаження (Run, RunOnce, RunServices), додавання
 *              та видалення запису автозавантаження поточного користувача.
 * Автор:       Грицай Д.В.
 */
#ifndef REGTOOL_STARTUP_H
#define REGTOOL_STARTUP_H
#include "RegUtil.h"

int  ListStartup();                                                           /* п.4, п.6: повертає кількість записів */
bool AddStartup(const std::wstring &wszName, const std::wstring &wszPath);    /* п.5: RegCreateKeyEx + RegSetValueEx  */
bool RemoveStartup(const std::wstring &wszName);                              /* RegDeleteValue                       */
bool VerifyStartup(const std::wstring &wszName, const std::wstring &wszPath); /* п.6: RegQueryValueEx + порівняння    */

#endif /* REGTOOL_STARTUP_H */
/* Кінець файлу Startup.h */
