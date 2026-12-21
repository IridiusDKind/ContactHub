#!/bin/sh
set -eu
cd "$(dirname "$0")"
umask 077
if ! command -v docker >/dev/null || ! docker compose version >/dev/null 2>&1; then
  echo 'Установите Docker Desktop или Docker Engine с Compose v2.' >&2
  exit 1
fi
if ! docker info >/dev/null 2>&1; then
  if [ "$(uname)" = Darwin ]; then
    echo 'Жду запуска Docker Desktop…'
    open -a Docker || exit 1
    for i in $(seq 1 60); do
      docker info >/dev/null 2>&1 && break
      sleep 2
    done
  fi
  docker info >/dev/null || exit 1
fi
if [ ! -f .env ]; then
  db=$(openssl rand -hex 24)
  app=$(openssl rand -hex 24)
  printf 'DB_PASSWORD=%s\nAPP_PASSWORD=%s\n' "$db" "$app" > .env
fi
if [ -f images.tar ]; then
  docker load -i images.tar
  docker compose up -d --no-build --pull never
else
  docker compose up -d --build
fi
url=http://127.0.0.1:8080
for i in $(seq 1 45); do
  if curl --max-time 2 -fs "$url/health" 2>/dev/null | grep -qx ok; then
    echo "Справочник готов. $url"
    if [ "$(uname)" = Darwin ]; then open "$url"; fi
    exit 0
  fi
  sleep 1
done
echo 'Сервер не ответил. Проверьте журнал командой docker compose logs --tail 30.' >&2
exit 1
