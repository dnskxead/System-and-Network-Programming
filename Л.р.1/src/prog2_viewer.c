/*
 * Файл:       prog2_viewer.c
 * Призначення: Програма №2 (віконна WinAPI) - "Візуалізація даних". Відображає
 *             data.dat у пам'ять і кожні 0,5 с (SetTimer/WM_TIMER) перемальовує
 *             вікно: кожне число - рядок із відповідної кількості символів "*".
 * Автор:      Грицай Д.В.
 */
#include "mmf_common.h"

#define IDT_REFRESH 1
#define TIMER_MS    500

/* Глобальні змінні програми */
static MMFCTX  g_Ctx;                      /* контекст відображеного файлу        */
static MMFOPTS g_Opt;                      /* параметри командного рядка          */
static int     g_aiSnap[MMF_MAX_ELEMS];    /* локальна копія масиву для малювання */
static int     g_nSnapCount = 0;           /* кількість елементів у копії         */
static int     g_nLocked    = 1;           /* 1 - останнє читання під mutex вдале */
static wchar_t g_szStatus[256] = L"";      /* рядок стану                         */
static HFONT   g_hFont = NULL;             /* моноширинний шрифт                  */

/* Малювання: критична секція (копія масиву) + виведення рядків із зірочок */
static void PaintWindow(HWND hwnd) {
  PAINTSTRUCT ps;
  HDC     hdc = BeginPaint(hwnd, &ps);
  HDC     hdcMem;
  HBITMAP hbmMem, hbmOld;
  HFONT   hFontOld;
  RECT    rcClient;
  TEXTMETRICW tm;
  wchar_t szLine[256];
  int     iIndex, nStars, nY, nSum, nAsc = 1, nDesc = 1, nRowH;

  GetClientRect(hwnd, &rcClient);
  hdcMem = CreateCompatibleDC(hdc);
  hbmMem = CreateCompatibleBitmap(hdc, rcClient.right, rcClient.bottom);
  hbmOld = (HBITMAP)SelectObject(hdcMem, hbmMem);
  FillRect(hdcMem, &rcClient, (HBRUSH)GetStockObject(WHITE_BRUSH));   /* очищення вікна */
  hFontOld = (HFONT)SelectObject(hdcMem, g_hFont);
  GetTextMetricsW(hdcMem, &tm);
  nRowH = tm.tmHeight + 1;

  /* ---- критична секція: читання масиву з MMF ---- */
  if (nMmfEnter(&g_Ctx, 1000)) {
    g_nSnapCount = g_Ctx.nCount;
    memcpy(g_aiSnap, g_Ctx.lpiData, g_Ctx.nCount * sizeof(int));
    MmfLeave(&g_Ctx, 0);
    g_nLocked = 1;
  } else {
    g_nLocked = 0;   /* mutex недоступний: показуємо попередній знімок */
  }
  /* ---- кінець критичної секції ---- */

  nSum = 0;
  for (iIndex = 0; iIndex < g_nSnapCount; iIndex++) {
    nSum += g_aiSnap[iIndex];
    if (iIndex > 0 && g_aiSnap[iIndex] < g_aiSnap[iIndex - 1]) nAsc = 0;
    if (iIndex > 0 && g_aiSnap[iIndex] > g_aiSnap[iIndex - 1]) nDesc = 0;
  }
  {
    SYSTEMTIME st;
    GetLocalTime(&st);
    swprintf(g_szStatus, 256, L"Елементів: %d | Сума: %d | Порядок: %ls | Mutex: %ls | %02d:%02d:%02d%ls",
             g_nSnapCount, nSum,
             nAsc ? L"за зростанням" : (nDesc ? L"за спаданням" : L"не відсортовано"),
             !g_Opt.nSync ? L"ВИМКНЕНО (--nosync)" : (g_nLocked ? L"OK" : L"ТАЙМАУТ"),
             st.wHour, st.wMinute, st.wSecond,
             g_Ctx.nAbandoned ? L" | був WAIT_ABANDONED" : L"");
  }

  nY = 4;
  SetBkMode(hdcMem, TRANSPARENT);
  for (iIndex = 0; iIndex < g_nSnapCount; iIndex++) {
    nStars = g_aiSnap[iIndex];
    if (nStars < 0) nStars = 0;
    if (nStars > 200) nStars = 200;
    swprintf(szLine, 256, L"%2d:%4d ", iIndex + 1, g_aiSnap[iIndex]);
    {
      int nLen = (int)wcslen(szLine), iStar;
      for (iStar = 0; iStar < nStars; iStar++) {
        szLine[nLen + iStar] = L'*';
      }
      szLine[nLen + nStars] = 0;
    }
    TextOutW(hdcMem, 4, nY, szLine, (int)wcslen(szLine));
    nY += nRowH;
  }
  SetTextColor(hdcMem, RGB(0, 70, 160));
  TextOutW(hdcMem, 4, nY + 6, g_szStatus, (int)wcslen(g_szStatus));

  BitBlt(hdc, 0, 0, rcClient.right, rcClient.bottom, hdcMem, 0, 0, SRCCOPY);
  SelectObject(hdcMem, hFontOld);
  SelectObject(hdcMem, hbmOld);
  DeleteObject(hbmMem);
  DeleteDC(hdcMem);
  EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  switch (uMsg) {
    case WM_CREATE:
      g_hFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                  FIXED_PITCH | FF_MODERN, L"Courier New");
      SetTimer(hwnd, IDT_REFRESH, TIMER_MS, NULL);     /* таймер 0,5 с */
      return 0;
    case WM_TIMER:
      if (wParam == IDT_REFRESH) {
        InvalidateRect(hwnd, NULL, FALSE);             /* запит на перемальовування */
      }
      return 0;
    case WM_ERASEBKGND:
      return 1;                                        /* фон заливається у WM_PAINT */
    case WM_PAINT:
      PaintWindow(hwnd);
      return 0;
    case WM_DESTROY:
      KillTimer(hwnd, IDT_REFRESH);
      if (g_hFont) DeleteObject(g_hFont);
      MmfClose(&g_Ctx);                                /* звільнення всіх ресурсів */
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
  WNDCLASSW wc;
  HWND      hwnd;
  MSG       msg;
  wchar_t   szErr[600];

  (void)hPrev; (void)lpCmd;
  MmfParseArgs(__argc, __argv, &g_Opt, 0);
  if (!nMmfOpen(&g_Ctx, &g_Opt, 0)) {                  /* перевірки з завдання: п. 1-6 */
    MultiByteToWideChar(CP_UTF8, 0, g_Ctx.szError, -1, szErr, 600);
    MessageBoxW(NULL, szErr, L"Програма №2 - помилка", MB_OK | MB_ICONERROR);
    return 1;
  }

  memset(&wc, 0, sizeof(wc));
  wc.lpfnWndProc   = WndProc;
  wc.hInstance     = hInst;
  wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
  wc.lpszClassName = L"MmfViewerClass";
  if (!RegisterClassW(&wc)) {
    MessageBoxW(NULL, L"RegisterClass не вдалося", L"Помилка", MB_OK | MB_ICONERROR);
    MmfClose(&g_Ctx);
    return 1;
  }
  hwnd = CreateWindowW(L"MmfViewerClass", L"Програма №2 - Візуалізація даних (MMF)",
           WS_OVERLAPPEDWINDOW, 40, 40, 980, 40 + 30 * 17 + 110, NULL, NULL, hInst, NULL);
  if (!hwnd) {
    MessageBoxW(NULL, L"CreateWindow не вдалося", L"Помилка", MB_OK | MB_ICONERROR);
    MmfClose(&g_Ctx);
    return 1;
  }
  ShowWindow(hwnd, nShow);
  UpdateWindow(hwnd);
  while (GetMessage(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  return (int)msg.wParam;
}

/* Кінець файлу prog2_viewer.c */
