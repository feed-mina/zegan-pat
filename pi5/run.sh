#!/usr/bin/env bash
# 대화 서버 켜기.  ./run.sh            = 켜기 (끄려면 Ctrl+C)
#                  ./run.sh --selftest = K10 없이 한 바퀴 점검
cd "$(dirname "$0")"
if [ ! -x .venv/bin/python ]; then echo "먼저 ./setup.sh 를 돌리세요."; exit 1; fi
exec .venv/bin/python talk_server.py "$@"
