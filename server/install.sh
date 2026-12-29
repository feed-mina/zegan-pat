#!/bin/sh
# 재간이 집(대화 + 사진첩)을 내 서버에 올린다. 여러 번 실행해도 괜찮다.
#   sh install.sh                    헤르메스를 스스로 찾는다
#   sh install.sh <컨테이너 이름>     헤르메스가 여러 개일 때 하나를 골라 준다
set -eu
cd "$(dirname "$0")"
stop() { echo "멈췄어요: $1"; exit 1; }
get() { sed -n "s/^$1=//p" .env 2>/dev/null | head -n 1 | tr -d "'\""; }
put() { umask 077; { grep -v "^$1=" .env 2>/dev/null || true; printf "%s='%s'\n" "$1" "$2"; } > .env.new; mv .env.new .env; }
rnd() { od -An -N"$1" -tx1 /dev/urandom | tr -d ' \n'; }
label() { docker inspect zegan-alerts --format '{{range .Config.Env}}{{println .}}{{end}}' 2>/dev/null | sed -n "s/^$1=//p" | head -n 1; }

command -v docker >/dev/null || stop "도커가 없어요. 호스팅어 서버 터미널에서 실행해 주세요."

# 1) 헤르메스 찾기
H=${1:-$(get HERMES_NAME)}
if [ -z "$H" ]; then
  found=$(docker ps --format '{{.Names}}' | grep -i hermes | grep -i gateway || docker ps --format '{{.Names}}' | grep -i hermes | grep -vi dashboard || true)
  [ -n "$found" ] || stop "돌고 있는 헤르메스를 찾지 못했어요."
  [ "$(printf '%s\n' "$found" | wc -l)" -eq 1 ] || { printf '%s\n' "$found"; stop "헤르메스가 여러 개예요. 위 이름 하나를 골라 'sh install.sh 이름' 으로 다시 실행해 주세요."; }
  H=$found
fi
docker inspect "$H" >/dev/null 2>&1 || stop "'$H' 라는 컨테이너가 없어요."
NET=$(docker inspect "$H" --format '{{range $k, $v := .NetworkSettings.Networks}}{{println $k}}{{end}}' | sed '/^$/d' | head -n 1)
case "$NET" in ""|host|none|bridge) stop "헤르메스의 연결 방식(${NET:-없음})은 아직 지원하지 않아요. 이 글을 알려 주세요." ;; esac
[ -z "$(docker port "$H" 8642 2>/dev/null)" ] || stop "헤르메스의 8642 문이 이미 서버 밖으로 열려 있어요. 그대로 켜면 인터넷에 드러나서 멈췄어요. 이 글을 알려 주세요."
echo "헤르메스: $H"

# 2) 설정 만들기 (처음 한 번)
if [ -z "$(get DOMAIN)" ]; then
  old=$(label DOMAIN)
  case "$old" in zegan-alerts.*) put DOMAIN "jaegan.${old#zegan-alerts.}" ;; *) stop "주소를 스스로 정하지 못했어요. server/.env 에 DOMAIN=주소 를 적고 다시 실행해 주세요." ;; esac
  for k in TRAEFIK_ENTRYPOINT TRAEFIK_CERTRESOLVER TRAEFIK_NETWORK; do v=$(label "$k"); [ -z "$v" ] || put "$k" "$v"; done
fi
[ -n "$(get PET_TOKEN)" ] || put PET_TOKEN "$(rnd 16)"
[ -n "$(get GALLERY_PASS)" ] || put GALLERY_PASS "$(rnd 5)"
[ -n "$(get WHISPER_MODEL)" ] || put WHISPER_MODEL small
put HERMES_NAME "$H"; put HERMES_NETWORK "$NET"; put HERMES_URL "http://$H:8642"

# 3) 헤르메스에 창구 켜기
if [ -z "$(get HERMES_KEY)" ]; then
  echo
  echo "헤르메스에 재간이용 창구를 켤게요. 서버 안에서만 쓰고, 검색·기억·할 일 도구만 줘요."
  echo "설정 파일은 바꾸기 전에 사본을 남겨요. 헤르메스가 한 번 껐다 켜져서 텔레그램 봇이 잠깐 쉬어요."
  printf "계속할까요? (y 를 누르고 Enter) "
  read -r yes < /dev/tty || yes=n
  case "$yes" in y|Y|ㅛ) ;; *) stop "헤르메스는 아무것도 바꾸지 않았어요. 준비되면 다시 실행해 주세요." ;; esac
  PY=$(docker exec "$H" sh -c 'for p in /opt/hermes/.venv/bin/python python3 python; do command -v "$p" && break; done' | head -n 1)
  [ -n "$PY" ] || stop "헤르메스 안에서 파이썬을 찾지 못했어요."
  out=$(docker exec -i -u 0 "$H" "$PY" - < connect_hermes.py) || stop "헤르메스 설정을 바꾸지 못했어요. 위 글을 알려 주세요."
  key=$(printf '%s\n' "$out" | sed -n 's/^KEY=//p' | tail -n 1)
  [ -n "$key" ] || stop "헤르메스 열쇠를 받지 못했어요."
  docker restart "$H" >/dev/null
  put HERMES_KEY "$key"
  echo "헤르메스를 다시 켰어요."
fi

# 4) 재간이 집 올리기
echo "재간이 집을 만들어요. 처음에는 몇 분 걸려요."
if [ -n "$(get TRAEFIK_NETWORK)" ]; then docker compose -f docker-compose.yml -f docker-compose.network.yml up -d --build
else docker compose up -d --build; fi

# 5) 확인
echo "잘 되는지 확인하고 있어요. 1~2분 걸려요."
url="https://$(get DOMAIN)"; home=no; talk=no; i=0
while [ $i -lt 45 ]; do
  [ $home = yes ] || ! curl -fsS --max-time 5 "$url/health" >/dev/null 2>&1 || home=yes
  [ $talk = yes ] || ! docker exec jaegan python -c 'import os,urllib.request as u;u.urlopen(u.Request(os.environ["HERMES_URL"]+"/v1/models",headers={"Authorization":"Bearer "+os.environ["HERMES_KEY"]}),timeout=5)' >/dev/null 2>&1 || talk=yes
  [ "$home$talk" = yesyes ] && break
  i=$((i + 1)); sleep 4
done
ear=$(docker exec jaegan python server/app.py --check 2>/dev/null) && hear=yes || hear=no    # 한마디를 만들어 받아써 본다
ear=$(printf '%s\n' "$ear" | tail -n 1)
echo
echo "${ear:-받아쓰기: 시험을 못 했어요}"
[ $home = yes ] && echo "사진첩: 열렸어요" || echo "사진첩: 아직 안 열려요"
[ -z "$(get GEMINI_KEY)" ] || [ "$(get TALK_AI)" = hermes ] || docker exec jaegan python server/google_talk.py --check || true    # 구글이 대답하는지 한마디 보내 본다
[ -z "$(get NOTES_AI)" ] || docker exec jaegan python server/notes.py --check || true    # 내 기록을 찾아 대답하는지 한 번 물어본다
[ $talk = yes ] && echo "헤르메스: 연결됐어요" || echo "헤르메스: 아직 연결이 안 돼요"
if [ "$home$talk$hear" != yesyesyes ]; then
  echo "아래 글을 알려 주세요."; docker compose logs --tail 15; exit 1
fi
cat <<END

다 됐어요!
  사진첩 주소: $url
  사진첩 암호: $(get GALLERY_PASS)

재간이의 secrets.h 에서 두 줄을 이렇게 바꾸고 보드에 다시 올려 주세요.
  #define PI_URL    "$url"
  #define PET_TOKEN "$(get PET_TOKEN)"

암호와 PET_TOKEN 이 보이는 이 화면은 남에게 보내지 마세요.
END
