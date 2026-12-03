/*
 * Файл:        DiskInfo.h
 * Призначення: інформація про логічні диски, їх типи, файлові системи, простір,
 *              тип носія (SSD/HDD) та точки монтування томів.
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_DISKINFO_H
#define DISKINFO_DISKINFO_H
#include "utils.h"

void ShowLogicalDrives();   /* п.1: GetLogicalDrives, GetLogicalDriveStrings        */
void ShowDriveTypes();      /* п.2: GetDriveType + пояснення типів                  */
void ShowVolumeInfo();      /* п.3: GetVolumeInformation + прапори ФС               */
void ShowDiskSpace();       /* п.4: GetDiskFreeSpaceEx                              */
void ShowMediaKind();       /* дод. C: SSD / HDD (StorageDeviceSeekPenaltyProperty) */
void ShowVolumes();         /* дод. D: FindFirstVolume, точки монтування, GUID      */

#endif /* DISKINFO_DISKINFO_H */
/* Кінець файлу DiskInfo.h */
