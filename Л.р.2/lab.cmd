@echo off
rem ===========================================================================
rem Файл:        lab.cmd
rem Призначення: Лабораторна робота №2 - автоматизація системних операцій
rem              засобами Batch/CMD (журнал, час NTP, процеси, архівування,
rem              перевірка мережі, диски, systeminfo).
rem Виклик:      lab.cmd <log> <каталог_архівування> <процес> <каталог_архівів> <IP> <макс_розмір_log_КБ>
rem Приклад:     lab.cmd lab.log d:\baza xx.exe d:\archive 192.168.1.2 500
rem Автор:       Грицай Д.В.
rem ===========================================================================
chcp 65001 >nul
setlocal EnableExtensions EnableDelayedExpansion

rem ---------------------------------------------------------------------------
rem Налаштування електронної пошти (можна задати змінними середовища до запуску).
rem Для автентифікації SMTP задайте SMTP_USER і SMTP_PASS.
rem ---------------------------------------------------------------------------
if not defined szSmtpServer set "szSmtpServer=smtp.example.com"
if not defined szMailFrom   set "szMailFrom=lab2@example.com"
if not defined szMailTo     set "szMailTo=admin@example.com"
if not defined nSmtpPort    set "nSmtpPort=587"

rem ---------------------------------------------------------------------------
rem Розбір та перевірка аргументів командного рядка (%1 ... %6)
rem ---------------------------------------------------------------------------
if "%~6"=="" goto :Usage
set "szLog=%~1"
set "szSrcDir=%~2"
set "szProcName=%~3"
set "szArchDir=%~4"
set "szTargetIp=%~5"
set "nLogMaxKb=%~6"
set "szScriptDir=%~dp0"
set "szIpList=%szScriptDir%ipon.txt"
rem аргумент 6 - лише цифри: після видалення цифр у рядку нічого не лишається
for /f "delims=0123456789" %%X in ("%nLogMaxKb%") do (
  echo Помилка: аргумент 6 має бути цілим числом ^(КБ^).
  exit /b 2
)

rem Мітка часу YYYYMMDD-HHMMSS (PowerShell; запасний варіант - wmic)
set "szStamp="
for /f %%T in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd-HHmmss" 2^>nul') do set "szStamp=%%T"
if not defined szStamp (
  for /f "tokens=2 delims==" %%T in ('wmic os get localdatetime /value 2^>nul') do set "szDt=%%T"
  if defined szDt set "szStamp=!szDt:~0,8!-!szDt:~8,6!"
)
if not defined szStamp set "szStamp=%date:~-4%%date:~3,2%%date:~0,2%-000000"
set "szYesterday="
for /f %%T in ('powershell -NoProfile -Command "Get-Date (Get-Date).AddDays(-1) -Format yyyyMMdd" 2^>nul') do set "szYesterday=%%T"

rem ===========================================================================
rem Крок 1. Перевірка існування log-файлу; створення; перший запис
rem ===========================================================================
if not exist "%szLog%" type nul > "%szLog%"
call :Log "Файл з ім'ям %szLog% відкрито або створено"

rem ===========================================================================
rem Крок 2. Синхронізація часу з NTP-сервером (w32tm /resync)
rem ===========================================================================
set "szOldTime=%date% %time%"
w32tm /resync /force >"%TEMP%\w32tm.out" 2>&1
set "nNtpCode=!errorlevel!"
set "szNewTime=%date% %time%"
call :Log "NTP: старий час !szOldTime!"
call :Log "NTP: оновлений час !szNewTime!"
if "!nNtpCode!"=="0" (
  call :Log "NTP: час синхронізовано успішно"
) else (
  call :Log "NTP: час НЕ оновлено (код !nNtpCode!; потрібні права адміністратора і служба Windows Time)"
)
type "%TEMP%\w32tm.out" >> "%szLog%"
del /q "%TEMP%\w32tm.out" 2>nul

rem ===========================================================================
rem Крок 3. Список усіх запущених процесів -> log
rem ===========================================================================
call :Log "Список запущених процесів (tasklist):"
tasklist >> "%szLog%" 2>&1

rem ===========================================================================
rem Крок 4. Завершення процесу з аргументу 3 (taskkill /IM %3 /F)
rem ===========================================================================
set "nProcFound=0"
for /f "tokens=1" %%P in ('tasklist /NH 2^>nul') do if /I "%%P"=="%szProcName%" set "nProcFound=1"
if "!nProcFound!"=="0" (
  call :Log "Процес %szProcName% не знайдено (завершувати нічого)"
) else (
  call :Log "Процес %szProcName% знайдено"
  taskkill /IM %szProcName% /F >nul 2>&1
  if errorlevel 1 (
    call :Log "Завершення процесу %szProcName% НЕ вдалося"
  ) else (
    call :Log "Процес %szProcName% успішно завершено"
  )
)

rem ===========================================================================
rem Крок 5. Видалення файлів *.TMP та temp* у каталозі з аргументу 2
rem ===========================================================================
set /a nDelCnt=0
if not exist "%szSrcDir%\" (
  call :Log "Каталог %szSrcDir% не існує: кроки 5-6 пропущено"
  goto :Step7
)
for /f "delims=" %%F in ('dir /b /a-d "%szSrcDir%\*.tmp" "%szSrcDir%\temp*" 2^>nul') do (
  del /f /q "%szSrcDir%\%%F" >nul 2>&1
  if not exist "%szSrcDir%\%%F" set /a nDelCnt+=1
)
call :Log "Видалено файлів *.TMP та temp*: !nDelCnt!"

rem ===========================================================================
rem Крок 6. ZIP-архів решти файлів: YYYYMMDD-HHMMSS.zip + копіювання в каталог %4
rem          Засіб архівування: PowerShell Compress-Archive
rem ===========================================================================
if not exist "%szArchDir%\" mkdir "%szArchDir%"
set "szZip=%szScriptDir%%szStamp%.zip"
powershell -NoProfile -Command "Compress-Archive -Path '%szSrcDir%\*' -DestinationPath '%szZip%' -Force" >nul 2>&1
if exist "%szZip%" (
  call :Log "Архів створено: %szZip%"
  copy /y "%szZip%" "%szArchDir%\" >nul
  if errorlevel 1 (
    call :Log "Копіювання архіву в %szArchDir% НЕ вдалося"
  ) else (
    call :Log "Архів скопійовано в %szArchDir%"
  )
) else (
  call :Log "Архів НЕ створено (каталог порожній або помилка Compress-Archive)"
)

rem ===========================================================================
rem Крок 7. Чи є архів за попередній день (YYYYMMDD-*.zip у каталозі %4)
rem ===========================================================================
:Step7
if not defined szYesterday (
  call :Log "Дату попереднього дня визначити не вдалося: крок 7 пропущено"
  goto :Step8
)
dir /b "%szArchDir%\%szYesterday%-*.zip" >nul 2>&1
if errorlevel 1 (
  call :Log "Архіву за попередній день (%szYesterday%) НЕМАЄ"
  call :SendMail "Lab2: немає архіву за %szYesterday%" "У каталозі %szArchDir% відсутній архів за попередній день."
) else (
  call :Log "Архів за попередній день (%szYesterday%) існує"
)

rem ===========================================================================
rem Крок 8. Видалення архівів старших за 30 днів у каталозі %4 (forfiles)
rem ===========================================================================
:Step8
set /a nOldFound=0
for /f %%L in ('forfiles /D -30 /P "%szArchDir%" /M *.zip /C "cmd /c echo @file" 2^>nul') do set /a nOldFound+=1
forfiles /D -30 /P "%szArchDir%" /M *.zip /C "cmd /c del @file" >nul 2>&1
set /a nOldLeft=0
for /f %%L in ('forfiles /D -30 /P "%szArchDir%" /M *.zip /C "cmd /c echo @file" 2^>nul') do set /a nOldLeft+=1
set /a nOldDeleted=nOldFound-nOldLeft
call :Log "Архівів старших за 30 днів: знайдено !nOldFound!, видалено !nOldDeleted!"

rem ===========================================================================
rem Крок 9. Перевірка підключення до Internet (ping 8.8.8.8)
rem ===========================================================================
ping -n 1 -w 2000 8.8.8.8 | find "TTL=" >nul
if errorlevel 1 (
  call :Log "Internet: підключення ВІДСУТНЄ (ping 8.8.8.8 не відповідає)"
) else (
  call :Log "Internet: підключення є (ping 8.8.8.8 успішний)"
)

rem ===========================================================================
rem Крок 10. Доступність комп'ютера %5 та його віддалене вимкнення
rem ===========================================================================
ping -n 1 -w 2000 %szTargetIp% | find "TTL=" >nul
if errorlevel 1 (
  call :Log "Комп'ютер %szTargetIp% НЕДОСТУПНИЙ: вимкнення не виконується"
) else (
  call :Log "Комп'ютер %szTargetIp% доступний, надсилається команда вимкнення"
  shutdown /m \\%szTargetIp% /s /t 0 >nul 2>&1
  if errorlevel 1 (
    call :Log "Команду shutdown на %szTargetIp% надіслати НЕ вдалося"
  ) else (
    call :Log "Команду shutdown на %szTargetIp% надіслано успішно"
  )
)

rem ===========================================================================
rem Крок 11. Список комп'ютерів у мережі (net view та arp -a) -> log
rem ===========================================================================
call :Log "Комп'ютери в мережі (net view):"
net view >> "%szLog%" 2>&1
call :Log "ARP-таблиця (arp -a):"
arp -a >> "%szLog%" 2>&1

rem ===========================================================================
rem Крок 12. Перевірка всіх IP з файлу ipon.txt
rem ===========================================================================
set /a nBadIp=0
set "szBadList="
if not exist "%szIpList%" (
  call :Log "Файл %szIpList% не знайдено: крок 12 пропущено"
  goto :Step13
)
for /f "usebackq eol=# tokens=1" %%I in ("%szIpList%") do (
  ping -n 1 -w 2000 %%I | find "TTL=" >nul
  if errorlevel 1 (
    call :Log "ipon.txt: %%I НЕДОСТУПНИЙ"
    set /a nBadIp+=1
    set "szBadList=!szBadList! %%I"
  ) else (
    call :Log "ipon.txt: %%I доступний"
  )
)
if !nBadIp! GTR 0 (
  call :Log "Недоступних адрес: !nBadIp!"
  call :SendMail "Lab2: недоступні IP" "Недоступні адреси з ipon.txt:!szBadList!"
) else (
  call :Log "Усі адреси з ipon.txt доступні"
)

rem ===========================================================================
rem Крок 13. Розмір log-файлу порівняно з аргументом 6 (КБ)
rem ===========================================================================
:Step13
for %%A in ("%szLog%") do set /a nLogKb=%%~zA/1024
if !nLogKb! GTR %nLogMaxKb% (
  call :Log "Розмір log-файлу !nLogKb! КБ перевищує ліміт %nLogMaxKb% КБ"
  call :SendMail "Lab2: log-файл завеликий" "Розмір %szLog% - !nLogKb! КБ, ліміт - %nLogMaxKb% КБ."
) else (
  call :Log "Розмір log-файлу !nLogKb! КБ (ліміт %nLogMaxKb% КБ) - у нормі"
)

rem ===========================================================================
rem Крок 14. Вільне/зайняте місце на всіх дисках (таблиця в log)
rem ===========================================================================
call :Log "Диски (значення в МБ):"
>>"%szLog%" echo Диск    Розмір_МБ    Вільно_МБ   Зайнято_МБ   Зайнято_%%
set /a nDiskRows=0
for /f "skip=1 tokens=1-3" %%a in ('wmic logicaldisk get caption^,freespace^,size 2^>nul') do (
  if not "%%c"=="" call :DiskRow %%a %%b %%c
)
rem запасний варіант (wmic відсутній у нових Windows): PowerShell Get-PSDrive
if !nDiskRows! EQU 0 (
  for /f "tokens=1-3" %%a in ('powershell -NoProfile -Command "Get-PSDrive -PSProvider FileSystem | ForEach-Object { '{0}: {1} {2}' -f $_.Name,$_.Free,($_.Used+$_.Free) }" 2^>nul') do call :DiskRow %%a %%b %%c
)

rem ===========================================================================
rem Крок 15. Результат systeminfo -> systeminfo-YYYYMMDD-HHMMSS.txt (каталог скрипта)
rem ===========================================================================
systeminfo > "%szScriptDir%systeminfo-%szStamp%.txt" 2>&1
if exist "%szScriptDir%systeminfo-%szStamp%.txt" (
  call :Log "systeminfo збережено: %szScriptDir%systeminfo-%szStamp%.txt"
) else (
  call :Log "systeminfo зберегти НЕ вдалося"
)

rem ===========================================================================
rem Крок 16. Автозапуск виконується окремим скриптом install_task.cmd (schtasks /create)
rem ===========================================================================
call :Log "Роботу скрипта завершено"
endlocal
exit /b 0

rem ===========================================================================
rem Підпрограми
rem ===========================================================================

rem :Log <текст> - запис рядка з датою/часом у log і на екран
:Log
>>"%szLog%" echo [%date% %time%] %~1
echo [%date% %time%] %~1
exit /b 0

rem :SendMail <тема> <текст> - лист через PowerShell Send-MailMessage
:SendMail
if /I "%szSmtpServer%"=="smtp.example.com" (
  call :Log "Email не надіслано (SMTP-сервер не налаштовано): %~1"
  exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -Command "$p=@{From='%szMailFrom%';To='%szMailTo%';Subject='%~1';Body='%~2';SmtpServer='%szSmtpServer%';Port=%nSmtpPort%;UseSsl=$true;Encoding=[Text.Encoding]::UTF8}; if($env:SMTP_USER){$p.Credential=New-Object Management.Automation.PSCredential($env:SMTP_USER,(ConvertTo-SecureString $env:SMTP_PASS -AsPlainText -Force))}; Send-MailMessage @p" >nul 2>&1
if errorlevel 1 (
  call :Log "Email НЕ надіслано: %~1"
  exit /b 1
)
call :Log "Email надіслано: %~1"
exit /b 0

rem :DiskRow <літера> <вільно_байт> <розмір_байт> - один рядок таблиці (байти -> МБ відкиданням 6 цифр)
:DiskRow
set /a nDiskRows+=1
set "szDisk=%~1"
set "szFree=%~2"
set "szSize=%~3"
rem залишити в числах лише цифри (wmic додає зайвий символ CR наприкінці рядка)
for /f "delims=0123456789" %%X in ("!szFree!") do set "szFree=!szFree:%%X=!"
for /f "delims=0123456789" %%X in ("!szSize!") do set "szSize=!szSize:%%X=!"
if "!szSize!"=="" exit /b 0
set "szFreeMb=0"
set "szSizeMb=0"
if not "!szFree:~6!"=="" set "szFreeMb=!szFree:~0,-6!"
if not "!szSize:~6!"=="" set "szSizeMb=!szSize:~0,-6!"
set /a nUsedMb=szSizeMb-szFreeMb
set /a nPct=0
if !szSizeMb! GTR 0 set /a nPct=nUsedMb*100/szSizeMb
>>"%szLog%" echo !szDisk!      !szSizeMb!      !szFreeMb!      !nUsedMb!      !nPct!
exit /b 0

:Usage
echo Використання: lab.cmd ^<log^> ^<каталог_архівування^> ^<процес^> ^<каталог_архівів^> ^<IP^> ^<макс_log_КБ^>
echo Приклад:      lab.cmd lab.log d:\baza xx.exe d:\archive 192.168.1.2 500
exit /b 1

rem Кінець файлу lab.cmd
