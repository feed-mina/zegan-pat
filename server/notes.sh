#!/bin/sh
# 재간이 비서 켜기: 내 깃허브 기록을 찾아 대답하게 한다. install.sh 를 먼저 한 서버에서 실행한다. 바꿀 때도 다시 실행하면 된다.
#   sh notes.sh         켜기 · AI 바꾸기
#   sh notes.sh off     끄기 (열쇠와 서버에 담아 둔 기록을 지운다)
set -eu
cd "$(dirname "$0")"
stop() { echo "멈췄어요: $1"; exit 1; }
get() { sed -n "s/^$1=//p" .env 2>/dev/null | head -n 1 | tr -d "'\""; }
put() { umask 077; { grep -v "^$1=" .env 2>/dev/null || true; [ -z "$2" ] || printf "%s='%s'\n" "$1" "$2"; } > .env.new; mv .env.new .env; }
up() {
  if [ -n "$(get TRAEFIK_NETWORK)" ]; then docker compose -f docker-compose.yml -f docker-compose.network.yml up -d --build
  else docker compose up -d --build; fi
}
# 열쇠를 화면에 안 보이게 받아 .env 에 넣는다: ask_key 이름 "안내"
ask_key() {
  echo "$2"
  [ -z "$(get "$1")" ] || echo "이미 넣은 열쇠를 그대로 쓰려면 그냥 Enter 만 누르세요."
  printf "열쇠 (화면에는 안 보여요): "
  stty -echo < /dev/tty 2>/dev/null || true
  read -r key < /dev/tty || key=""
  stty echo < /dev/tty 2>/dev/null || true
  echo
  key=$(printf '%s' "$key" | tr -d " \t\r'\"")
  if [ -n "$key" ]; then
    printf '%s' "$key" | grep -Eq '^[A-Za-z0-9_.-]{20,300}$' || stop "열쇠 모양이 아니에요. 복사한 글을 다시 확인해 주세요."
    put "$1" "$key"
  fi
  [ -n "$(get "$1")" ] || stop "열쇠가 없어요."
}
trap 'stty echo < /dev/tty 2>/dev/null || true' EXIT INT TERM

[ -n "$(get HERMES_KEY)" ] || stop "재간이 집이 아직 없어요. sh install.sh 를 먼저 해 주세요."

if [ "${1:-}" = off ]; then
  for k in NOTES_AI NOTES_GITHUB_TOKEN NOTES_CLAUDE_KEY NOTES_GEMINI_KEY NOTES_COMPANY; do put "$k" ""; done
  up
  echo "기록 비서를 껐어요. 서버에 담아 둔 기록과 열쇠도 지웠어요. 깃허브에서 만든 열쇠는 깃허브 설정에서 지워 주세요."
  exit 0
fi

cat <<'END'
기록에서 찾은 글 몇 토막을 어느 AI 에 보낼까요? (찾는 일은 이 서버 안에서 해요)
  1) 클로드 유료      보낸 글을 학습에 쓰지 않아요
  2) 구글 유료        보낸 글을 서비스 개선에 쓰지 않아요. 결제가 이어진 프로젝트의 열쇠가 필요해요
  3) 구글 무료        보낸 글을 구글이 서비스 개선에 쓰고, 사람이 볼 수도 있어요
  4) AI 에 안 보내기   찾은 기록의 날짜와 제목만 말해요
대답 글은 어느 쪽이든 목소리로 바꾸려고 마이크로소프트 목소리 서비스로 가요.
END
printf "번호를 누르고 Enter: "
read -r pick < /dev/tty || pick=""
case "$pick" in
  1) want=claude; ask_key NOTES_CLAUDE_KEY "클로드 열쇠(https://platform.claude.com/settings/keys 에서 만든 것)를 붙여 넣고 Enter 를 눌러 주세요." ;;
  2) want=google-paid; ask_key NOTES_GEMINI_KEY "결제가 이어진 구글 프로젝트의 열쇠(https://aistudio.google.com/apikey)를 붙여 넣고 Enter 를 눌러 주세요. 통역용 무료 열쇠와 따로 둬요." ;;
  3) want=google-free; [ -n "$(get GEMINI_KEY)" ] || stop "구글 열쇠가 아직 없어요. sh translate.sh 를 먼저 해 주세요." ;;
  4) want=titles ;;
  *) stop "1, 2, 3, 4 가운데 하나를 눌러 주세요. 아무것도 바꾸지 않았어요." ;;
esac
echo
ask_key NOTES_GITHUB_TOKEN "깃허브 열쇠를 붙여 넣고 Enter 를 눌러 주세요. 기록 저장소 하나만, 읽기만 되는 열쇠여야 해요."
put NOTES_AI "$want"

echo "재간이 집에 비서를 넣어요. 처음에는 몇 분 걸려요."
up
sleep 3
echo
echo "기록을 받아 와서 한 번 물어볼게요. 처음에는 1~3분 걸려요."
docker exec jaegan python server/notes.py --check || stop "위 글을 알려 주세요. 열쇠는 보내지 마세요."
echo
echo "비서 준비 끝! 재간이의 대화 화면에서 A 를 누르고 \"어제 회의록 뭐 있어?\" 하고 물어보세요."
