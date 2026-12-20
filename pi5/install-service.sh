#!/usr/bin/env bash
# 파이를 켤 때마다 대화 서버가 저절로 켜지게 한다 (systemd 서비스).
#   쓰는 법:  ./install-service.sh          등록하고 바로 켠다
#             ./install-service.sh remove   등록을 지운다
#   상태 보기: systemctl status k10-pet-talk     기록 보기: journalctl -u k10-pet-talk -n 30
set -e
cd "$(dirname "$0")"
DIR="$(pwd)"
UNIT=/etc/systemd/system/k10-pet-talk.service

if [ "$1" = "remove" ]; then
  sudo systemctl disable --now k10-pet-talk 2>/dev/null || true
  sudo rm -f "$UNIT"
  sudo systemctl daemon-reload
  echo "지웠다."
  exit 0
fi

if [ ! -x .venv/bin/python ]; then echo "먼저 ./setup.sh 를 돌리세요."; exit 1; fi
if [ ! -f .env ]; then echo ".env 가 없습니다. 먼저 ./setup.sh 를 돌리세요."; exit 1; fi

sudo tee "$UNIT" >/dev/null <<UNITEOF
[Unit]
Description=K10 pet talk server
After=network-online.target
Wants=network-online.target

[Service]
User=$(id -un)
WorkingDirectory=${DIR}
ExecStart=${DIR}/.venv/bin/python ${DIR}/talk_server.py
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
UNITEOF

sudo systemctl daemon-reload
sudo systemctl enable --now k10-pet-talk
sleep 2
systemctl --no-pager --lines=5 status k10-pet-talk || true
echo ""
echo "등록했다. 이제 파이를 껐다 켜도 대화 서버가 저절로 켜진다."
