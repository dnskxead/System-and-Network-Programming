/*
 * Файл:        DiskSmart.cpp
 * Призначення: перебір \\.\PhysicalDriveN; опис пристрою (IOCTL_STORAGE_QUERY_PROPERTY) і читання
 *              атрибутів SMART командою ATA SMART READ DATA через IOCTL_ATA_PASS_THROUGH:
 *              температура, години роботи, переназначені сектори, знос SSD, загальний стан.
 *              Потрібні права адміністратора; NVMe та деякі USB-контролери не підтримують ATA-команд.
 * Автор:       Грицай Д.В.
 */
#include "DiskSmart.h"
#include <winioctl.h>
#include <ntddscsi.h>
#include <cstddef>
#include <vector>

#define SMART_CMD        0xB0
#define SMART_READ_DATA  0xD0
#define SMART_READ_THR   0xD1

struct ATA_BUF {
  ATA_PASS_THROUGH_EX apt;
  ULONG               ulFiller;
  BYTE                abData[512];
};

/* Виконує SMART-команду (D0 - значення, D1 - порогові значення); abOut - 512 байт */
static bool AtaSmart(HANDLE hDisk, BYTE bFeature, BYTE *abOut, DWORD *lpdwErr) {
  ATA_BUF b;
  memset(&b, 0, sizeof(b));
  b.apt.Length             = sizeof(ATA_PASS_THROUGH_EX);
  b.apt.AtaFlags           = ATA_FLAGS_DATA_IN;
  b.apt.DataTransferLength = 512;
  b.apt.TimeOutValue       = 10;
  b.apt.DataBufferOffset   = offsetof(ATA_BUF, abData);
  b.apt.CurrentTaskFile[0] = bFeature;   /* Features   */
  b.apt.CurrentTaskFile[1] = 1;          /* SectorCount*/
  b.apt.CurrentTaskFile[2] = 1;          /* SectorNumber */
  b.apt.CurrentTaskFile[3] = 0x4F;       /* CylLow  - сигнатура SMART */
  b.apt.CurrentTaskFile[4] = 0xC2;       /* CylHigh - сигнатура SMART */
  b.apt.CurrentTaskFile[5] = 0xA0;       /* Drive/Head */
  b.apt.CurrentTaskFile[6] = SMART_CMD;  /* Command    */
  DWORD dwRet = 0;
  if (!DeviceIoControl(hDisk, IOCTL_ATA_PASS_THROUGH, &b, sizeof(b), &b, sizeof(b), &dwRet, NULL)) {
    *lpdwErr = GetLastError();
    return false;
  }
  memcpy(abOut, b.abData, 512);
  return true;
}

static const char *AttrName(BYTE bId) {
  switch (bId) {
    case 1:   return "Raw Read Error Rate";
    case 3:   return "Spin-Up Time";
    case 5:   return "Reallocated Sectors Count";
    case 9:   return "Power-On Hours";
    case 12:  return "Power Cycle Count";
    case 177: return "Wear Leveling Count";
    case 190: return "Airflow Temperature";
    case 194: return "Temperature";
    case 196: return "Reallocation Event Count";
    case 197: return "Current Pending Sector Count";
    case 198: return "Offline Uncorrectable";
    case 231: return "SSD Life Left";
    case 233: return "Media Wearout Indicator";
    case 241: return "Total LBAs Written";
    default:  return NULL;
  }
}

static const char *BusName(STORAGE_BUS_TYPE n) {
  switch ((int)n) {
    case 1: return "SCSI"; case 2: return "ATAPI"; case 3: return "ATA"; case 4: return "1394";
    case 5: return "SSA"; case 6: return "Fibre"; case 7: return "USB"; case 8: return "RAID";
    case 9: return "iSCSI"; case 10: return "SAS"; case 11: return "SATA"; case 12: return "SD";
    case 13: return "MMC"; case 17: return "NVMe"; default: return "інша";
  }
}

void ShowSmartInfo() {
  Title("B. SMART фізичних дисків (DeviceIoControl: IOCTL_STORAGE_QUERY_PROPERTY, IOCTL_ATA_PASS_THROUGH)");
  Out("Для читання потрібні права адміністратора.\n");
  int nFound = 0;
  for (int iDrive = 0; iDrive < 16; iDrive++) {
    wchar_t wszPath[64];
    swprintf(wszPath, 64, L"\\\\.\\PhysicalDrive%d", iDrive);
    HANDLE hDisk = CreateFileW(wszPath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD dwOpenErr = GetLastError();
    if (hDisk == INVALID_HANDLE_VALUE) {
      hDisk = CreateFileW(wszPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);   /* без прав на дані - лише опис */
      if (hDisk == INVALID_HANDLE_VALUE) {
        if (iDrive == 0) Out("\\\\.\\PhysicalDrive0: не відкрито (%s)\n", ErrorText(dwOpenErr).c_str());
        continue;
      }
    }
    nFound++;
    Out("\n--- PhysicalDrive%d ---\n", iDrive);

    /* Опис пристрою */
    STORAGE_PROPERTY_QUERY q;
    memset(&q, 0, sizeof(q));
    q.PropertyId = StorageDeviceProperty;
    q.QueryType  = PropertyStandardQuery;
    BYTE  abDesc[1024];
    DWORD dwRet = 0;
    if (DeviceIoControl(hDisk, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), abDesc, sizeof(abDesc), &dwRet, NULL)) {
      STORAGE_DEVICE_DESCRIPTOR *lpD = (STORAGE_DEVICE_DESCRIPTOR *)abDesc;
      Out("  Модель   : %s %s\n", lpD->VendorIdOffset ? (char *)abDesc + lpD->VendorIdOffset : "",
          lpD->ProductIdOffset ? (char *)abDesc + lpD->ProductIdOffset : "");
      if (lpD->SerialNumberOffset) Out("  Серійний : %s\n", (char *)abDesc + lpD->SerialNumberOffset);
      Out("  Шина     : %s;  знімний: %s\n", BusName(lpD->BusType), lpD->RemovableMedia ? "так" : "ні");
    } else {
      Out("  IOCTL_STORAGE_QUERY_PROPERTY: %s\n", ErrorText(GetLastError()).c_str());
    }

    BYTE  abData[512], abThr[512];
    DWORD dwErr = 0;
    if (!AtaSmart(hDisk, SMART_READ_DATA, abData, &dwErr)) {
      Out("  SMART: недоступно (IOCTL_ATA_PASS_THROUGH: %s)\n", ErrorText(dwErr).c_str());
      Out("         (потрібні права адміністратора; NVMe/USB-контролери можуть не підтримувати ATA SMART)\n");
      CloseHandle(hDisk);
      continue;
    }
    bool bThr = AtaSmart(hDisk, SMART_READ_THR, abThr, &dwErr);
    Out("  %-4s %-30s %-6s %-6s %-6s %s\n", "ID", "Атрибут", "Знач.", "Найг.", "Поріг", "RAW");
    bool bWarn = false;
    int  nTemp = -1;
    for (int i = 0; i < 30; i++) {
      const BYTE *lpb = abData + 2 + i * 12;
      BYTE bId = lpb[0];
      if (!bId) continue;
      BYTE bThrVal = 0;
      if (bThr) for (int j = 0; j < 30; j++) if (abThr[2 + j * 12] == bId) bThrVal = abThr[2 + j * 12 + 1];
      unsigned long long ullRaw = 0;
      for (int k = 5; k >= 0; k--) ullRaw = (ullRaw << 8) | lpb[5 + k];
      if (bThrVal && lpb[3] <= bThrVal) bWarn = true;
      if ((bId == 194 || bId == 190) && nTemp < 0) nTemp = (int)(ullRaw & 0xFF);
      const char *szName = AttrName(bId);
      Out("  %-4u %-30s %-6u %-6u %-6u %llu\n", (unsigned)bId, szName ? szName : "(виробничий)", (unsigned)lpb[3], (unsigned)lpb[4], (unsigned)bThrVal, ullRaw);
    }
    if (nTemp >= 0) Out("  Температура: %d °C\n", nTemp);
    Out("  Загальний стан за порогами SMART: %s\n", bWarn ? "ПОПЕРЕДЖЕННЯ (атрибут нижче порога)" : "OK");
    CloseHandle(hDisk);
  }
  if (nFound == 0) Out("Фізичних дисків не відкрито (немає прав або пристрої недоступні).\n");
}

/* Кінець файлу DiskSmart.cpp */
