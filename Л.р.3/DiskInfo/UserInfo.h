/*
 * Файл:        UserInfo.h
 * Призначення: ім'я комп'ютера, поточний користувач, SID, групи безпеки, рівень UAC.
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_USERINFO_H
#define DISKINFO_USERINFO_H
#include "utils.h"

void ShowComputerName();   /* п.6: GetComputerName, GetComputerNameEx */
void ShowUserInfo();       /* п.7: GetUserName, SID, групи, UAC       */

#endif /* DISKINFO_USERINFO_H */
/* Кінець файлу UserInfo.h */
