@echo off
rem ===========================================================================
rem Файл:        install_task.cmd
rem Призначення: крок 16 - створення завдання Планувальника (щоденно о 02:00),
rem              що запускає lab.cmd з параметрами. Запускати від адміністратора.
rem Виклик:      install_task.cmd <log> <каталог_архівування> <процес> <каталог_архівів> <IP> <макс_log_КБ>
rem Автор:       Грицай Д.В.
rem ===========================================================================
chcp 65001 >nul
if "%~6"=="" (
  echo Використання: install_task.cmd ^<log^> ^<каталог_архівування^> ^<процес^> ^<каталог_архівів^> ^<IP^> ^<макс_log_КБ^>
  exit /b 1
)
set "szDir=%~dp0"
schtasks /create /tn "Lab2_Backup" /sc daily /st 02:00 /rl highest /f /tr "cmd /c cd /d \"%szDir%\" && lab.cmd \"%~1\" \"%~2\" %~3 \"%~4\" %~5 %~6"
if errorlevel 1 (
  echo Не вдалося створити завдання.
  exit /b 1
)
echo Завдання Lab2_Backup створено. Перевірка: schtasks /query /tn Lab2_Backup /v /fo list
rem Кінець файлу install_task.cmd
