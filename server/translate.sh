#!/bin/sh
# 재간이 실시간 통역 켜기. install.sh 를 먼저 한 서버에서 실행한다. 열쇠를 바꿀 때도 다시 실행하면 된다.
set -eu
cd "$(dirname "$0")"
stop() { echo "멈췄어요: $1"; exit 1; }
get() { sed -n "s/^$1=//p" .env 2>/dev/null | head -n 1 | tr -d "'\""; }
put() { umask 077; { grep -v "^$1=" .env 2>/dev/null || true; printf "%s='%s'\n" "$1" "$2"; } > .env.new; mv .env.new .env; }

[ -n "$(get HERMES_KEY)" ] || stop "재간이 집이 아직 없어요. sh install.sh 를 먼저 해 주세요."
echo "구글 AI 스튜디오(https://aistudio.google.com/apikey)에서 만든 열쇠를 붙여 넣고 Enter 를 눌러 주세요."
[ -z "$(get GEMINI_KEY)" ] || echo "이미 넣은 열쇠를 그대로 쓰려면 그냥 Enter 만 누르세요."
printf "열쇠 (화면에는 안 보여요): "
trap 'stty echo < /dev/tty 2>/dev/null || true' EXIT INT TERM
stty -echo < /dev/tty 2>/dev/null || true
read -r key < /dev/tty || key=""
stty echo < /dev/tty 2>/dev/null || true
echo
key=$(printf '%s' "$key" | tr -d " \t\r'\"")
if [ -n "$key" ]; then
  printf '%s' "$key" | grep -Eq '^[A-Za-z0-9_.-]{20,200}$' || stop "열쇠 모양이 아니에요. 복사한 글을 다시 확인해 주세요."
  put GEMINI_KEY "$key"
fi
[ -n "$(get GEMINI_KEY)" ] || stop "열쇠가 없어요."

echo "재간이 집에 통역을 넣어요. 처음에는 몇 분 걸려요."
if [ -n "$(get TRAEFIK_NETWORK)" ]; then docker compose -f docker-compose.yml -f docker-compose.network.yml up -d --build
else docker compose up -d --build; fi
sleep 3
echo
echo "한국어 한마디를 영어로 옮겨 볼게요. 15초쯤 걸려요."
docker exec jaegan python server/interp.py --check || stop "위 글을 알려 주세요. 열쇠는 보내지 마세요."
echo
echo "통역 준비 끝! 재간이의 「통역」 화면에서 A 를 누르면 시작해요."
