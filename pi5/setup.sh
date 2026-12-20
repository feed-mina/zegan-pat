#!/usr/bin/env bash
# 라즈베리파이5에서 처음 한 번만 돌린다. 필요한 것을 설치하고 .env 를 만든다.
#   쓰는 법:  cd zegan-pat/pi5 && ./setup.sh
set -e
cd "$(dirname "$0")"

echo "== 1/4 필요한 프로그램 설치 (ffmpeg, 파이썬 가상환경). 비밀번호를 물으면 파이 비밀번호를 넣는다"
sudo apt update
sudo apt install -y ffmpeg python3-venv

echo "== 2/4 파이썬 가상환경 만들기 (.venv)"
python3 -m venv .venv
.venv/bin/pip install --upgrade pip
.venv/bin/pip install -r requirements.txt

echo "== 3/4 설정 파일 (.env)"
if [ -f .env ]; then
  echo "이미 .env 가 있어서 그대로 둔다."
else
  cp .env.example .env
  TOKEN="$(python3 -c 'import secrets; print(secrets.token_hex(16))')"
  sed -i "s/^PET_TOKEN=.*/PET_TOKEN=${TOKEN}/" .env
  chmod 600 .env
  echo ".env 를 만들고 PET_TOKEN 을 무작위 글자로 채웠다."
fi

echo "== 4/4 끝"
ADDR="$(hostname -I 2>/dev/null | awk '{print $1}')"
echo ""
echo "이제 할 일:"
echo "  1) 클로드 열쇠 넣기:   nano .env   → ANTHROPIC_API_KEY= 뒤에 붙여 넣고 Ctrl+O, Enter, Ctrl+X"
echo "  2) 혼자 점검:          ./run.sh --selftest"
echo "  3) 켜기:               ./run.sh"
echo "  4) 켤 때마다 자동으로:  ./install-service.sh"
echo ""
echo "K10 의 secrets.h 에 적을 두 줄 (PC에서):"
echo "  #define PI_URL    \"http://${ADDR:-파이주소}:8080\""
echo "  #define PET_TOKEN \"$(grep '^PET_TOKEN=' .env | cut -d= -f2-)\""
