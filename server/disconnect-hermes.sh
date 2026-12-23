#!/bin/sh
# 헤르메스에서 재간이용으로 바꾼 줄만 되돌리고, 재간이 집을 끈다. 사진은 지우지 않는다.
set -eu
cd "$(dirname "$0")"
H=$(sed -n "s/^HERMES_NAME=//p" .env | tr -d "'")
PY=$(docker exec "$H" sh -c 'for p in /opt/hermes/.venv/bin/python python3 python; do command -v "$p" && break; done' | head -n 1)
docker exec -i -u 0 "$H" "$PY" - off < connect_hermes.py >/dev/null
docker restart "$H" >/dev/null
grep -v '^HERMES_KEY=' .env > .env.new && mv .env.new .env
docker stop jaegan >/dev/null 2>&1 || true
echo "헤르메스를 되돌렸고 재간이 집을 껐어요. 다시 쓰려면 sh install.sh"
