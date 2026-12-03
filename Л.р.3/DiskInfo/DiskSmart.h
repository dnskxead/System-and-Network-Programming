/*
 * Файл:        DiskSmart.h
 * Призначення: додаткове завдання B - дані SMART фізичних дисків (DeviceIoControl).
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_DISKSMART_H
#define DISKINFO_DISKSMART_H
#include "utils.h"

void ShowSmartInfo();   /* IOCTL_STORAGE_QUERY_PROPERTY + IOCTL_ATA_PASS_THROUGH (SMART READ DATA / THRESHOLDS) */

#endif /* DISKINFO_DISKSMART_H */
/* Кінець файлу DiskSmart.h */
