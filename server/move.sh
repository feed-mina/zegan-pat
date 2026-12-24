#!/bin/sh
# 서버를 옮긴 뒤, 새 서버에서 한 번 실행한다: 버스·전철 서버(zegan-alerts)와 재간이 집(jaegan)의 주소를 새 서버 것으로 바꾸고 켠다.
#   sh server/move.sh                           새 주소를 스스로 찾는다
#   sh server/move.sh srv2260120.hstgr.cloud    주소를 직접 적는다
# 지우는 것은 없다. 고치는 설정 파일(.env)은 옆에 .env.before-move 로 사본을 남긴다. 여러 번 실행해도 괜찮다.
set -eu
cd "$(dirname "$0")"
stop() { echo "멈췄어요: $1"; exit 1; }
get() { sed -n "s/^$2=//p" "$1" 2>/dev/null | head -n 1 | tr -d "'\""; }
put() { ( umask 077; { grep -v "^$2=" "$1" 2>/dev/null || true; printf "%s='%s'\n" "$2" "$3"; } > "$1.new" ); cat "$1.new" > "$1"; rm -f "$1.new"; }   # 파일 주인과 권한은 그대로
keep() { [ -e "$1.before-move" ] || cp -p "$1" "$1.before-move"; }

command -v docker >/dev/null || stop "도커가 없어요. 호스팅어 새 서버의 터미널에서 실행해 주세요."
NEW=${1:-$(hostname -f 2>/dev/null || hostname)}
case "$NEW" in srv[0-9]*.hstgr.cloud) ;; srv[0-9]*) NEW="${NEW%%.*}.hstgr.cloud" ;; *) stop "새 서버 주소를 스스로 못 찾았어요. 'sh server/move.sh srv숫자.hstgr.cloud' 로 다시 실행해 주세요." ;; esac
[ "$NEW" != srv1869569.hstgr.cloud ] || stop "여기는 옛 서버예요. 새 서버의 터미널에서 실행해 주세요."
echo "새 서버: $NEW"
free=$(df -Pk / | awk 'NR==2{print int($4/1048576)}')
echo "남은 저장 공간: ${free}GB"
[ "$free" -ge 6 ] || stop "저장 공간이 6GB 보다 적어요. 먼저 자리를 비워야 해요."

# 문지기(Traefik)의 설정 이름을 돌고 있는 것에서 읽는다. 못 읽으면 쓰던 값을 그대로 둔다
T=$(docker ps --format '{{.Names}}' | grep -i traefik | head -n 1 || true)
[ -n "$T" ] || stop "문지기(Traefik)가 돌고 있지 않아요. 이 글을 알려 주세요."
args=$(docker inspect "$T" --format '{{range .Args}}{{println .}}{{end}}{{range .Config.Env}}{{println .}}{{end}}')
CERT=$(printf '%s\n' "$args" | sed -n 's/^--certificatesresolvers\.\([^.]*\)\..*/\1/p' | head -n 1)
DOOR=$(printf '%s\n' "$args" | sed -n 's/^--entry[pP]oints\.\([^.]*\)\.address=.*:443.*/\1/p' | head -n 1)
WEB=$(docker inspect "$T" --format '{{.HostConfig.NetworkMode}}')
if [ "$WEB" = host ]; then WEB=""; else WEB=$(docker inspect "$T" --format '{{range $k, $v := .NetworkSettings.Networks}}{{println $k}}{{end}}' | sed '/^$/d' | head -n 1); fi
door() { [ -z "$CERT" ] || put "$1" TRAEFIK_CERTRESOLVER "$CERT"; [ -z "$DOOR" ] || put "$1" TRAEFIK_ENTRYPOINT "$DOOR"; put "$1" TRAEFIK_NETWORK "$WEB"; }

# 1) 버스·전철 서버
echo; echo "1) 버스·전철 서버를 새 주소로 바꿔요."
Z=$(docker inspect zegan-alerts --format '{{index .Config.Labels "com.docker.compose.project.working_dir"}}' 2>/dev/null || true)
[ -n "$Z" ] && [ -f "$Z/.env" ] || stop "zegan-alerts 의 설정 파일을 못 찾았어요. (${Z:-컨테이너가 없음}) 이 글을 알려 주세요."
keep "$Z/.env"; put "$Z/.env" DOMAIN "zegan-alerts.$NEW"; door "$Z/.env"
if [ -n "$WEB" ]; then ( cd "$Z" && docker compose -f docker-compose.yml -f docker-compose.network.yml up -d )
else ( cd "$Z" && docker compose up -d ); fi
bus=no; i=0
while [ $i -lt 30 ]; do
  ! curl -fsS --max-time 5 "https://zegan-alerts.$NEW/api/live/health" >/dev/null 2>&1 || { bus=yes; break; }
  i=$((i + 1)); sleep 4
done
[ $bus = yes ] && echo "버스·전철 서버: 열렸어요" || echo "버스·전철 서버: 아직 안 열려요"

# 2) 재간이 집. 옮겨 온 설정이 있으면 이어 쓴다 (암호와 PET_TOKEN 이 그대로라 보드를 안 고쳐도 된다)
echo; echo "2) 재간이 집을 켜요."
if [ ! -f .env ]; then
  old=$(find /root /home /opt /srv /docker -maxdepth 8 -path '*/server/.env' -type f 2>/dev/null | while read -r f; do ! grep -q '^PET_TOKEN=' "$f" || { echo "$f"; break; }; done)
  if [ -n "$old" ]; then cp -p "$old" .env; echo "옮겨 온 설정을 찾았어요: $old"; else echo "옮겨 온 설정이 없어서 새로 만들어요. 암호와 PET_TOKEN 이 바뀌어요."; fi
fi
docker volume inspect jaegan_data >/dev/null 2>&1 && echo "사진첩 자료: 새 서버에 있어요" || echo "사진첩 자료: 새 서버에 없어요 (빈 사진첩으로 시작해요)"
H=hermes-agent-wwpy-gateway-1
docker inspect "$H" >/dev/null 2>&1 || H=""
if [ -f .env ]; then
  keep .env; put .env DOMAIN "jaegan.$NEW"; door .env
  if [ -n "$H" ] && [ -n "$(get .env HERMES_KEY)" ]; then   # 옮겨 온 헤르메스에 우리 창구가 그대로 있나
    now=$(docker exec "$H" sh -c 'cat "${HERMES_HOME:-/opt/data}/.env"' 2>/dev/null | sed -n 's/^API_SERVER_KEY=//p' | tail -n 1 | tr -d "'\"")
    [ "$now" = "$(get .env HERMES_KEY)" ] || put .env HERMES_KEY ""
  fi
fi
home=yes; if [ -n "$H" ]; then sh install.sh "$H" || home=no; else sh install.sh || home=no; fi

echo
echo "── 정리 ──"
[ $bus = yes ] && echo "버스·전철·가사: 됐어요" || echo "버스·전철·가사: 안 돼요 (docker logs --tail 15 $T 의 글을 알려 주세요)"
[ $home = yes ] && echo "대화·사진첩: 됐어요" || echo "대화·사진첩: 안 돼요 (위 글을 알려 주세요)"
[ -n "$(get .env GEMINI_KEY)" ] && echo "통역: 열쇠가 있어요" || echo "통역: 열쇠가 없어요. sh server/translate.sh 를 한 번 해 주세요"
echo "보드 설정에 적을 주소: https://zegan-alerts.$NEW · https://jaegan.$NEW"
[ "$bus$home" = yesyes ]
