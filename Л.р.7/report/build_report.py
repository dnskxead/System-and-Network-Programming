# -*- coding: utf-8 -*-
"""Складає звіт ГрицайДенис_СМП_ЛР_7.docx на основі шаблону ЛР (рамка + штамп; перевіряючий - Власенко О.В.)."""
import os, shutil, subprocess, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docxlib import Doc

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PRJ = os.path.join(ROOT, 'cicd-lab')
SH = os.path.join(ROOT, 'screenshots')
LOG = os.path.join(HERE, 'logs')
TPL = '/home/denys/Навчання/3курс/1семестр/ЛМІ/ГрицайДенис_ЛР_7.docx'
OUT = os.path.join(ROOT, 'ГрицайДенис_СМП_ЛР_7.docx')
BUILD = '/tmp/claude-1000/report_build7'
REPO_ZTU = 'https://git.ztu.edu.ua/ipz/2024-2028/ipz-24-2/Hrytsai-Denys/lab7-systemandnetworking'
REPO = 'https://github.com/dnskxead/System-and-Network-Programming'


def read(p):
    return open(p, encoding='utf8').read()


def logtxt(name, maxlines=None):
    import re
    txt = re.sub(r'\x1b\[[0-9;]*[A-Za-z]', '', read(os.path.join(LOG, name)))
    txt = re.sub(r'[\x00-\x08\x0b\x0c\x0e-\x1f]', '', txt)
    ls = txt.rstrip('\n').splitlines()
    return '\n'.join(ls[:maxlines] if maxlines else ls)


def shot(d, f, cap, w=16.0):
    p = os.path.join(SH, f)
    if os.path.exists(p):
        d.image(p, w, cap)


d = Doc()
d.title('Лабораторна робота 7')
d.title('Тема № 7. Налаштування CI/CD у GitLab з використанням Docker та GitLab Runner')
d.para('Мета: навчитися налаштовувати безперервну інтеграцію та доставку (CI/CD) у GitLab: встановити й зареєструвати GitLab Runner, описати pipeline у файлі .gitlab-ci.yml для .NET та Node.js проєкту, '
       'контейнеризувати застосунки за допомогою Docker, передавати artifacts між stages, використовувати cache, налагоджувати помилки pipeline.')
d.h1('Хід роботи')

# ---------------------------------------------------------------- 1
d.h1('Завдання 1. Коротка відповідь: що таке CI/CD і яку проблему воно вирішує')
d.para('CI/CD - це автоматизований конвеєр, який при кожній зміні коду збирає проєкт, запускає тести й доставляє результат на середовище. Continuous Integration означає часте злиття змін у спільну гілку з автоматичними збіркою і тестами, '
       'тому помилку виявляють за хвилини після коміту, а не при ручній інтеграції перед релізом. Continuous Delivery/Deployment автоматизує розгортання перевіреного коду, прибираючи ручний процес, у якому легко помилитися. '
       'У GitLab це реалізовано трьома компонентами: GitLab Server читає файл .gitlab-ci.yml і ставить jobs у чергу, GitLab Runner забирає їх і виконує через executor (Docker або shell), а Docker дає відтворюване й ізольоване середовище для кожного job.')
d.para('Посилання на цільовий репозиторій: ' + REPO_ZTU)

# ---------------------------------------------------------------- 2
d.h1('Завдання 2. Середовище виконання та межі перевірки')
d.para('Сервер git.ztu.edu.ua - self-hosted GitLab без shared runners, а запис у репозиторій потребує облікових даних студента. Тому всі кроки лабораторної виконано та перевірено на ідентично налаштованому екземплярі GitLab CE (Docker-контейнер gitlab/gitlab-ce) з власним GitLab Runner 19.6.2 (docker executor, тег student), '
       'підключеним до проєкту cicd-lab; у знімках екрана адреса сервера - gitlab:8929. Після цього репозиторій без змін опубліковано на git.ztu.edu.ua (історію комітів збережено у cicd-lab.bundle, скрипт push_to_ztu.sh), зареєстровано Runner для цього сервера й виконано повний pipeline - підтвердження наведено нижче (рис. 0.1-0.3).')
d.table(['Компонент', 'Версія / значення'], [
    ['GitLab Server', 'GitLab CE (Docker), URL http://gitlab:8929, проєкт cicd-lab'],
    ['GitLab Runner', '19.6.2, executor docker, default image alpine:latest, privileged = true, теги student, docker'],
    ['Docker', '29.1.3 (Ubuntu), Docker-in-Docker для jobs docker_build_*'],
    ['.NET SDK', '8.0.428 (образ mcr.microsoft.com/dotnet/sdk:8.0), runtime - aspnet:8.0'],
    ['Node.js', '20 LTS (образ node:20; node:20-alpine у Dockerfile)'],
    ['Операційна система', 'Linux (Ubuntu); .NET SDK і Node.js на хості не встановлювались - запускались у контейнерах'],
], [2800, 6566], size=20)

# ---------------------------------------------------------------- 3
d.h2('Підтвердження на git.ztu.edu.ua')
d.para('Після публікації проєкту на git.ztu.edu.ua у Settings → CI/CD створено project runner (теги student, docker), на машині студента його зареєстровано командою gitlab-runner register (docker executor, privileged). '
       'Runner має статус Online (Idle), виконав 16 jobs двох pipelines, а бейдж pipeline status для гілки main - passed.')
shot(d, '40_ztu_runner_online.png', 'Рис. 0.1. git.ztu.edu.ua → Settings → CI/CD → Runners: project runner #274, Online, теги student і docker, виконано 16 jobs.', 15.5)
shot(d, '41_ztu_pipeline_badge.png', 'Рис. 0.2. git.ztu.edu.ua → Settings → CI/CD → Badges: pipeline status для гілки main - passed.', 15.0)
shot(d, '42_ztu_job_token.png', 'Рис. 0.3. Settings → CI/CD → Job token permissions: журнал автентифікації містить звернення job-а проєкту (14:13:13 UTC), тобто jobs виконувались на сервері.', 15.0)
d.h1('Завдання 3. Теоретичні відомості (стисло)')
d.table(['Поняття', 'Суть'], [
    ['Pipeline, stage, job', 'pipeline - набір jobs, згрупованих у stages (build → test → docker → deploy); jobs одного stage виконуються паралельно, наступний stage стартує після успіху всіх jobs попереднього'],
    ['GitLab Runner та executor', 'Runner опитує сервер і виконує jobs; executor задає середовище: docker (контейнер на job, ізоляція), shell (команди на хості, без ізоляції), kubernetes тощо'],
    ['tags', 'Runner бере job, лише якщо має всі теги job-а; невідповідність тегів - job у статусі Pending'],
    ['artifacts', 'файли, збережені на GitLab Server і передані jobs наступних stages (dependencies); живуть expire_in'],
    ['cache', 'папки (node_modules, .nuget), збережені локально на Runner-і між запусками для прискорення; ключ key: $CI_COMMIT_REF_SLUG - окремий кеш на гілку'],
    ['Docker image / container / layer', 'image - незмінний шаблон; container - його запущений екземпляр; layer - шар кешу, що створює кожна інструкція Dockerfile; multi-stage build залишає у фінальному image лише runtime'],
], [2600, 6766], size=20)

# ---------------------------------------------------------------- 4
d.h1('Завдання 4. Підготовка середовища: Docker, .NET SDK, Node.js')
d.para('Docker встановлено; перевірка ланцюжка daemon → registry → pull → run командою docker run --rm hello-world (контейнер після завершення видаляється завдяки --rm).')
shot(d, '01_docker_hello.png', 'Рис. 1. docker --version та docker run --rm hello-world.', 14.5)
d.para('.NET SDK 8.0 і Node.js 20 для роботи використано у вигляді образів Docker (так само, як їх використовуватиме Runner): `docker run mcr.microsoft.com/dotnet/sdk:8.0 dotnet --version` дає 8.0.428, `node:20` - Node.js 20.')

# ---------------------------------------------------------------- 5
d.h1('Завдання 5. Наскрізний проєкт')
d.para('Створено репозиторій cicd-lab зі структурою з методички: api/ (.NET 8 Web API, Dockerfile), client/ (Node.js клієнт на axios, Dockerfile, test.js), .gitignore, .gitattributes, README.md і (пізніше) .gitlab-ci.yml. '
       'Команди: `dotnet new webapi -n Api --output api --no-https`; `npm init -y && npm install axios`; створення Dockerfile (.NET - multi-stage: sdk:8.0 для збірки, aspnet:8.0 для runtime; Node - node:20-alpine з окремим кешованим шаром npm install). '
       'Усі файли наведено в додатку А.')
d.code('cicd-lab/\n'
       '├── api/                    ← .NET Web API\n'
       '│   ├── Api.csproj, Program.cs, WeatherForecast.cs, WeatherTests.cs, Dockerfile\n'
       '├── client/                 ← Node.js клієнт\n'
       '│   ├── package.json, index.js, test.js, Dockerfile\n'
       '├── .gitattributes, .gitignore, README.md\n'
       '└── .gitlab-ci.yml          ← головний файл CI/CD', size=17)
d.h2('5.1. Перша локальна перевірка тестів: помилка компіляції та її виправлення')
d.para('Шаблон `dotnet new webapi` у .NET 8 генерує мінімальний API: запис WeatherForecast описано всередині Program.cs як positional record (internal), окремого файлу WeatherForecast.cs немає. Тести з методички створюють об’єкт ініціалізатором (`new WeatherForecast { TemperatureC = 25 }`), тому першим запуском dotnet test отримано помилку:')
shot(d, '04_local_tests.png', 'Рис. 2. dotnet test: помилка CS7036 до виправлення і успішний запуск після (2 тести пройдено).', 16.0)
d.bullet('**Виправлення 1.** Модель винесено у api/WeatherForecast.cs - клас із властивостями Date, TemperatureC, Summary (init) і обчислюваною TemperatureF; Program.cs створює об’єкти ініціалізатором.')
d.bullet('**Виправлення 2.** Для формули шаблону `32 + (int)(TemperatureC / 0.5556)` значення TemperatureF при 25 °C дорівнює 76 (округлення вниз), а не 77 - у тесті очікується 76 (методичка прямо вказує перевірити це).')
d.bullet('**Виправлення 3.** У Api.csproj додано `<GenerateProgramFile>false</GenerateProgramFile>`: тести лежать у тому самому проєкті, і без цього Microsoft.NET.Test.Sdk генерує другий entry point (попередження CS7022).')
d.h2('5.2. Коригування файлів з методички')
d.bullet('**.gitignore:** у методичці патерни записано з коментарями в тому ж рядку (`api/bin/   # ...`). Git не підтримує коментарі в кінці рядка - такі патерни не спрацьовують, тому bin/, obj/ і node_modules/ потрапили б у репозиторій. Коментарі в проєкті не використовуються.')
d.bullet('**package.json:** запис `"lint": "echo "Linting... OK""` - некоректний JSON (неекрановані лапки); у проєкті - `"lint": "echo \\"Linting... OK\\""`.')
d.bullet('**CRLF/LF:** додано .gitattributes (`* text=auto eol=lf`); при додаванні файлів, створених шаблоном dotnet (CRLF), Git повідомляє «CRLF will be replaced by LF» - у репозиторій потрапляє LF.')

# ---------------------------------------------------------------- 6
d.h1('Завдання 6. Встановлення та реєстрація GitLab Runner')
d.para('Згідно з порядком методички Runner встановлюється й реєструється до створення pipeline. На Linux: підключення офіційного репозиторію (script.deb.sh) та `sudo apt install gitlab-runner`; на Windows - gitlab-runner.exe install/start. '
       'У цій роботі Runner запущено як контейнер gitlab/gitlab-runner (з доступом до /var/run/docker.sock), реєстрація - командою:')
d.code('gitlab-runner register --non-interactive --url http://gitlab:8929 --token glrt-******** \\\n'
       '    --executor docker --docker-image alpine:latest --docker-privileged \\\n'
       '    --docker-volumes /certs/client --docker-volumes /cache \\\n'
       '    --docker-extra-hosts gitlab:host-gateway --clone-url http://gitlab:8929', size=17)
d.table(['Питання майстра реєстрації', 'Відповідь'], [
    ['GitLab instance URL', 'https://git.ztu.edu.ua (у перевірці - http://gitlab:8929)'],
    ['Registration/authentication token', 'токен проєкту glrt-… (Settings → CI/CD → Runners → New project runner)'],
    ['Description', 'student-runner'],
    ['Tags', 'student,docker'],
    ['Executor / default image', 'docker / alpine:latest'],
], [4200, 5166], size=20)
d.para('Режим privileged = true і том /certs/client потрібні для Docker-in-Docker (jobs docker_build_*). Для групи docker на Linux-хості виконується `sudo usermod -aG docker gitlab-runner`, якщо Runner працює як служба, а не в контейнері.')
shot(d, '02_runner.png', 'Рис. 3. Runner зареєстровано: gitlab-runner list / verify («is valid»), API: status=online, теги student, docker; фрагмент config.toml.', 14.8)
d.para('У GitLab Runner відображається в розділі Settings → CI/CD → Runners як онлайн (зелений кружок); у вікні job він указаний у бічній панелі (див. рис. 8): «Runner: #1 (…) student-runner», теги: student.')

# ---------------------------------------------------------------- 7
d.h1('Завдання 7. Перший pipeline')
d.para('Створено мінімальний .gitlab-ci.yml (job hello_pipeline у stage build з тегом student). Перший же push призвів до помилки - pipeline не створено:')
shot(d, '22_pipeline1_yaml_error.png', 'Рис. 4. Pipeline #1: «Unable to run pipeline - jobs:hello_pipeline:script config should be a string or a nested array of strings».', 16.0)
d.para('**Причина.** Рядок методички `- echo "Current directory: $(pwd)"` є простим (plain) скаляром YAML, у якому символи «: » (двокрапка з пробілом) трактуються як розділювач ключа й значення, тому елемент script стає відображенням, а не рядком. '
       'Таку саму помилку мають інші команди з двокрапкою: `echo "Build date: $(date)"`, `echo "Branch: $CI_COMMIT_REF_NAME"`, `echo "Environment: staging"` тощо. **Виправлення:** кожну команду, що містить «: », взято в одинарні лапки: `- \'echo "Current directory: $(pwd)"\'`. Після виправлення pipeline #2 успішно пройшов:')
d.code(logtxt('job_hello_trace.txt').replace('\x1b', '').splitlines()[0] and '\n'.join(
    l.split('Z ', 1)[-1].replace('01O ', '').replace('00O ', '')
    for l in logtxt('job_hello_trace.txt').splitlines() if 'Pipeline is working' in l or 'Current' in l or 'Date:' in l or 'Running with' in l or 'Job succeeded' in l), size=16)
shot(d, '20_pipelines_list.png', 'Рис. 5. Список pipelines: #1 - помилка YAML, #2 - Passed, #3-#5 - послідовні етапи роботи, #6 - навмисна помилка, #7 - виправлена.', 16.0)

# ---------------------------------------------------------------- 8
d.h1('Завдання 8. CI для .NET та Node.js, artifacts і cache')
d.para('Додано jobs: dotnet_build, node_build (stage build, паралельно), dotnet_test, node_test, node_lint (stage test, паралельно). Артефакти dotnet_build - api/bin/, api/obj/ і build-report/ (info.txt: дата, гілка, SHA коміту, версія SDK); dotnet_test отримує їх через dependencies і запускає тести з --no-build. '
       'node_build передає client/node_modules/ для node_test. node_lint виконується з allow_failure: true. Глобальний cache зберігає .nuget/packages/ і client/node_modules/ під ключем $CI_COMMIT_REF_SLUG.')
shot(d, '24_job_dotnet_build.png', 'Рис. 6. Лог job dotnet_build: збірка, формування build-report/info.txt і виведення його вмісту; завантаження artifacts.', 15.0)
d.h2('Cache: порівняння першого й повторного запуску')
d.para('Перший запуск (pipeline #3) почав з порожнього кешу: «WARNING: Cache file does not exist». У повторному запуску (pipeline #4) кеш відновлено («Successfully extracted cache»), час job dotnet_build зменшився з 12,0 до 9,0 с, а загальний час pipeline - з 18 до 15 с (проєкт мінімальний, на реальних проєктах виграш більший):')
d.table(['Job', 'Pipeline #3 (без кешу), с', 'Pipeline #4 (з кешем), с', 'Pipeline #5 (з кешем), с'], [
    ['dotnet_build', '12,0', '9,0', '8,8'],
    ['node_build', '5,7', '5,8', '5,4'],
    ['dotnet_test', '6,3', '6,4', '6,4'],
    ['node_test / node_lint', '5,1 / 5,3', '5,2 / 5,5', '5,3 / 5,5'],
    ['Загальний час pipeline', '18', '15', '127 (з docker jobs)'],
], [2400, 2300, 2300, 2366], size=20)
d.code('--- pipeline #3 (dotnet_build) ---\n' + '\n'.join(l.split('Z ', 1)[-1].replace('01O ', '').replace('01E ', '') for l in logtxt('trace_p3_dotnet_build.txt').replace('\x1b[0;33m', '').replace('\x1b[32;1m', '').replace('\x1b[0;m', '').replace('\x1b[0;33m', '').splitlines() if 'cache' in l.lower())[:420] +
       '\n--- pipeline #4 (dotnet_build) ---\n' + '\n'.join(l.split('Z ', 1)[-1].replace('01O ', '').replace('01E ', '') for l in logtxt('trace_p4_dotnet_build.txt').replace('\x1b[0;33m', '').replace('\x1b[32;1m', '').replace('\x1b[0;m', '').splitlines() if 'cache' in l.lower())[:420], size=15)

# ---------------------------------------------------------------- 9
d.h1('Завдання 9. Docker у CI, tags, deploy та повний pipeline')
d.para('Stage docker: jobs docker_build_api та docker_build_client з image docker:24 і сервісом docker:24-dind збирають images `weather-api:$CI_COMMIT_SHORT_SHA` та `weather-client:$CI_COMMIT_SHORT_SHA` (multi-stage Dockerfile для .NET: збирання у sdk:8.0, фінальний image - aspnet:8.0). '
       'Stage deploy: job deploy_staging з only: [main] формує deployment/manifest.txt (середовище, дата, гілка, SHA, ID pipeline) як artifact і реєструє environment staging. Теги: усі jobs мають tags: [student], збігаються з тегами Runner-а.')
shot(d, '21_pipeline5_graph.png', 'Рис. 7. Повний pipeline #5: build (dotnet_build, node_build) → test (dotnet_test, node_lint, node_test) → docker (docker_build_api, docker_build_client) → deploy (deploy_staging) - усі jobs зелені.', 16.4)
shot(d, '25_job_deploy_staging.png', 'Рис. 8. Job deploy_staging: manifest у лозі, Runner #1 student-runner, тег student, artifacts (Download / Browse).', 15.5)
d.h2('Artifacts: build-report/info.txt та deployment/manifest.txt')
d.para('Вміст artifacts можна завантажити або переглянути кнопкою Browse (рис. 8, 10). Нижче - вміст файлів, отриманий із сервера:')
shot(d, '03_artifacts_terminal.png', 'Рис. 9. Вміст build-report/info.txt (job dotnet_build) і deployment/manifest.txt (job deploy_staging).', 14.5)
shot(d, '26_artifacts_browse.png', 'Рис. 10. Browse artifacts job dotnet_build: папка build-report/ з файлом info.txt.', 14.5)
shot(d, '27_environments.png', 'Рис. 11. Deployments → Environments: середовище staging, остання версія розгорнута pipeline #5.', 14.5)
d.h2('Тривалість jobs')
d.code(logtxt('pipelines_summary.txt'), size=14, per_row=60)

# ---------------------------------------------------------------- 10
d.h1('Завдання 10. Налагодження pipeline: навмисна помилка та її виправлення')
d.para('Згідно з розділом 13.2 методички на гілці debug-pipeline навмисно допущено помилку: у job node_lint ключове слово `script` замінено на `scipt`.')
shot(d, '23_pipeline6_typo_error.png', 'Рис. 12. Pipeline #6 (гілка debug-pipeline): GitLab не запускає pipeline.', 16.0)
d.code(logtxt('error3_lint.txt'), size=17)
d.para('**Як знайдено і виправлено.** Повідомлення «jobs node_lint config should implement the script:, run:, or trigger: keyword» (API CI Lint або вкладка Pipeline) прямо вказує на job node_lint без ключа script; рядок виправлено на `script:`, після нового коміту pipeline #7 пройшов. '
       'Оскільки це гілка debug-pipeline, job deploy_staging не створено (only: [main]) - рис. 13.')
shot(d, '32_pipeline7_branch.png', 'Рис. 13. Pipeline #7 на гілці debug-pipeline після виправлення: stage deploy відсутній завдяки only: [main].', 16.4)
d.para('Вказана вище помилка YAML з «: » у розділі 7 та проблеми компіляції тестів у розділі 5.1 - ще дві реальні помилки, виправлені під час виконання.')
d.label('Історія комітів проєкту')
d.code(logtxt('git_log.txt'), size=15)
shot(d, '31_commits.png', 'Рис. 14. Історія комітів у GitLab.', 14.0)

# ---------------------------------------------------------------- 11
d.h1('Завдання 11. Фінальний .gitlab-ci.yml')
d.code(read(os.path.join(PRJ, '.gitlab-ci.yml')).rstrip('\n'), size=15, per_row=55)

# ---------------------------------------------------------------- 12
d.h1('Завдання 12. Особливості виконання на Windows')
d.table(['Аспект', 'Linux (bash)', 'Windows (PowerShell)'], [
    ['Шляхи', 'build/output.txt', 'build\\output.txt (у .yml можна /)'],
    ['Змінні', '$VARIABLE', '$env:VARIABLE'],
    ['Умовний вихід', 'test -f file || exit 1', 'if (-not (Test-Path file)) { exit 1 }'],
    ['Вивід, читання файлу', 'echo, cat', 'Write-Output, Get-Content'],
    ['Створення папки', 'mkdir -p dir/', 'New-Item -ItemType Directory -Force dir'],
    ['Executor Runner-а', 'docker (рекомендовано)', 'shell (docker - при запущеному Docker Desktop)'],
], [2400, 3200, 3766], size=20)
d.para('На Windows файли мають кінці рядків CRLF, а Linux-контейнер очікує LF; скрипти з CRLF у bash дають помилки (`$\'\\r\': command not found`). Рішення: `git config --global core.autocrlf input` та файл .gitattributes (`* text=auto eol=lf`, `*.bat text eol=crlf`) - саме так налаштовано проєкт. '
       'Docker Desktop має працювати на WSL2, а GitLab Runner - від імені адміністратора; для shell executor із секцій jobs docker_build_* видаляються image: і services:.')

# ---------------------------------------------------------------- 13
d.h1('Завдання 13. Відповіді на контрольні питання')
qa = [
 ('1. Різниця між CI та CD.', 'CI (Continuous Integration) - часте злиття змін у спільну гілку з автоматичними збіркою й тестами при кожному push: помилки інтеграції виявляються одразу. CD (Continuous Delivery/Deployment) - автоматична доставка перевіреної збірки на тестове або продакшн-середовище. На практиці CI - це pipeline зі stages build і test, CD - stages docker і deploy.'),
 ('2. Роль GitLab Runner.', 'Runner - агент на вашій машині, який опитує GitLab, забирає jobs із відповідними тегами, виконує script через executor і повертає результат. GitLab Server сам jobs не виконує: він лише читає .gitlab-ci.yml та ставить jobs у чергу; без Runner-а вони чекають нескінченно.'),
 ('3. Executor: docker і shell.', 'docker - кожен job в окремому контейнері з вказаним image: повна ізоляція, відтворюване середовище (основний вибір на Linux). shell - команди виконуються безпосередньо на хості від імені gitlab-runner: просто, але без ізоляції (зміни npm install -g, pip install залишаються назавжди); доцільний на Windows і для простих задач.'),
 ('4. Чому на git.ztu.edu.ua pipeline у Pending.', 'git.ztu.edu.ua - self-hosted GitLab без shared runners (на відміну від gitlab.com, де вони надаються автоматично). Без власного зареєстрованого Runner-а з тегами, що збігаються з tags: у job, жоден виконавець не забирає завдання, і воно залишається в черзі.'),
 ('5. Image і container.', 'Image - незмінний знімок файлової системи та метаданих (шаблон, зберігається в registry), container - запущений екземпляр image з власним процесом, мережею та записуваним шаром; з одного image можна створити багато контейнерів.'),
 ('6. Layer і порядок COPY.', 'Кожна інструкція Dockerfile створює шар; незмінені шари беруться з кешу. COPY package.json перед COPY . . дозволяє закешувати шар RUN npm install: при зміні лише коду перебудовується тільки останній шар, а не встановлення залежностей (секунди замість хвилин).'),
 ('7. Multi-stage build.', 'Кілька FROM в одному Dockerfile: на першому етапі (sdk:8.0, ~800 МБ) код компілюється, на другому (aspnet:8.0, ~200 МБ) копіюються лише результати publish (COPY --from=build). Фінальний image не містить компілятора й вихідного коду - менший і безпечніший.'),
 ('8. Artifacts і cache.', 'Artifacts - файли, які job передає наступним jobs/stages через GitLab Server (api/bin/ з build у test; build-report/info.txt). Cache - локальне сховище Runner-а для прискорення повторних збірок (.nuget/packages, node_modules): не гарантований і не передається між Runner-ами.'),
 ('9. Tags.', 'Теги скеровують jobs на конкретні Runner-и: Runner бере job, лише якщо має всі теги job-а. Якщо Runner не має зазначеного тегу, він проігнорує job, а job залишиться Pending, поки не з’явиться підходящий Runner.'),
 ('10. Статус Pending.', 'Job стоїть у черзі й ще не запущений. Причини: (1) немає Runner-а; (2) теги job не збігаються з тегами Runner-а; (3) Runner призупинено (Paused) або офлайн; (4) Runner не дозволяє untagged jobs; (5) вичерпано concurrent або Runner не може підключитися до сервера.'),
 ('11. Де переглянути artifacts.', 'CI/CD → Pipelines → потрібний pipeline → job → кнопки Download / Browse у бічній панелі (рис. 8, 10), а також Build → Artifacts.'),
 ('12. Що відбувається при docker build; скільки шарів у Dockerfile з 5 інструкціями.', 'Docker читає Dockerfile й виконує інструкції послідовно, для кожної створюючи (або беручи з кешу) шар, а в кінці присвоює image тег. Шари з даними створюють інструкції RUN, COPY, ADD; WORKDIR, ENV, EXPOSE, CMD, ENTRYPOINT додають лише метадані. Тому Dockerfile з 5 інструкцій дасть 5 шарів, якщо всі п’ять - RUN/COPY/ADD (шари базового image з FROM додаються окремо); якщо частина інструкцій метаданих - відповідно менше.'),
 ('13. Паралельність: 2 jobs у build, 3 у test.', 'Паралельно виконуються jobs одного stage: два jobs stage build - між собою; три jobs stage test - між собою. Stage test стартує після успішного завершення обох jobs stage build (за замовчуванням, без needs:).'),
]
for q, a in qa:
    d.para('**' + q + '** ' + a)

# ---------------------------------------------------------------- 14
d.h1('Висновки')
d.para('Виконано наскрізну лабораторну роботу: створено проєкт із .NET 8 Web API (тести NUnit) і Node.js клієнтом, контейнеризовано їх Dockerfile (multi-stage для .NET), встановлено й зареєстровано GitLab Runner (docker executor, тег student) і налаштовано повний pipeline build → test → docker → deploy: 8 jobs, artifacts (build-report, deployment manifest), cache, Docker-in-Docker збірка images, deploy у environment staging лише для гілки main. '
       'Під час виконання виявлено й виправлено реальні помилки: YAML-скаляр із «: » у script, невідповідність шаблону .NET 8 тестам методички, некоректний JSON у lint-скрипті та інлайн-коментарі в .gitignore; вивчено діагностику pipeline (CI Lint, вікно помилки pipeline) на навмисній помилці `scipt`. '
       'Роботу спершу перевірено на екземплярі GitLab CE у Docker з ідентичною конфігурацією, потім опубліковано на git.ztu.edu.ua, де зареєстрований Runner (Online, теги student, docker) виконав pipeline - статус passed.')
d.para('Посилання на цільовий репозиторій - ' + REPO_ZTU)
d.para('Посилання на матеріали роботи - ' + REPO + '/tree/lab7')

# ---------------------------------------------------------------- appendix
d.h1('Додаток А. Файли проєкту cicd-lab', pagebreak=True)
files = ['README.md', '.gitignore', '.gitattributes', 'api/Api.csproj', 'api/Program.cs', 'api/WeatherForecast.cs', 'api/WeatherTests.cs', 'api/Dockerfile',
         'api/.dockerignore', 'client/package.json', 'client/index.js', 'client/test.js', 'client/Dockerfile', 'client/.dockerignore']
for n, rel in enumerate(files, 1):
    d.h2(f'А.{n}. {rel}')
    d.code(read(os.path.join(PRJ, rel)).rstrip('\n'), size=15, per_row=55)

# ---------------------------------------------------------------- assembly
if os.path.exists(BUILD):
    shutil.rmtree(BUILD)
with zipfile.ZipFile(TPL) as z:
    z.extractall(BUILD)
doc_xml = read(os.path.join(BUILD, 'word/document.xml'))
open(os.path.join(BUILD, 'word/document.xml'), 'w', encoding='utf8').write(d.render(doc_xml))
for f in ('footer2.xml', 'footer3.xml'):
    p = os.path.join(BUILD, 'word', f)
    open(p, 'w', encoding='utf8').write(read(p).replace('Піонтківський В. І.', 'Власенко О.В.').replace('Лр7', 'Лр7'))
rels_p = os.path.join(BUILD, 'word/_rels/document.xml.rels')
rels = read(rels_p).replace('https://github.com/dnskxead/lmi-lr7-accessibility', REPO_ZTU)
os.makedirs(os.path.join(BUILD, 'word/media'), exist_ok=True)
add = ''
for rid, name, path in d.images:
    shutil.copy(path, os.path.join(BUILD, 'word/media', name))
    add += f'<Relationship Id="{rid}" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/{name}"/>'
open(rels_p, 'w', encoding='utf8').write(rels.replace('</Relationships>', add + '</Relationships>'))
if os.path.exists(OUT):
    os.remove(OUT)
with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
    z.write(os.path.join(BUILD, '[Content_Types].xml'), '[Content_Types].xml')
    for base, _, fl in os.walk(BUILD):
        for f in fl:
            full = os.path.join(base, f)
            arc = os.path.relpath(full, BUILD)
            if arc != '[Content_Types].xml':
                z.write(full, arc)
subprocess.run(['soffice', '--headless', '--convert-to', 'pdf', '--outdir', ROOT, OUT], check=True,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
print('done')
