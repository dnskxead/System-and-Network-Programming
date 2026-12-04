#!/bin/bash
# Публікація проєкту з повною історією комітів у репозиторій git.ztu.edu.ua.
# Потрібні: ваш логін і персональний токен доступу GitLab (Settings → Access Tokens, scope write_repository).
# Автор: Грицай Д.В.
set -e
ZTU=https://git.ztu.edu.ua/ipz/2024-2028/ipz-24-2/Hrytsai-Denys/lab7-systemandnetworking.git
WORK=$(mktemp -d)
git clone "$(dirname "$(readlink -f "$0")")/cicd-lab.bundle" "$WORK/cicd-lab"      # історія комітів із bundle
cd "$WORK/cicd-lab"
git remote set-url origin "$ZTU"
git push -u origin main                 # Git запитає логін і токен
git push origin debug-pipeline          # гілка з демонстрацією виправлення помилки

# Далі (розділ 5 методички): Settings → CI/CD → Runners → New project runner, теги student,docker; потім:
#   gitlab-runner register --url https://git.ztu.edu.ua --token glrt-XXXX --executor docker \
#       --docker-image alpine:latest --docker-privileged --docker-volumes /certs/client --docker-volumes /cache
# Теги Runner-а мають точно збігатися з tags: [student] у .gitlab-ci.yml (інакше pipeline буде Pending).
