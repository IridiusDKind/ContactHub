#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ -e images.tar ]; then
  echo 'images.tar уже существует. Перенесите его перед повторной подготовкой.'
  exit 1
fi
docker image save -o images.tar contacthub-local:1.1 postgres:17-alpine
echo 'Перенесите images.tar рядом со start.command на компьютере с такой же архитектурой процессора.'
