# 재간이 집. 저장소 맨 위 폴더에서 만든다(compose 가 알아서 한다).
FROM python:3.12-slim
RUN apt-get update && apt-get install -y --no-install-recommends ffmpeg fonts-noto-cjk fonts-noto-core libfribidi0 && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY server/requirements.txt server/
RUN pip install --no-cache-dir -r server/requirements.txt
COPY pi5/talk_server.py pi5/
COPY server/app.py server/explain.py server/google_talk.py server/interp.py server/notes.py server/login.html server/gallery.html server/
RUN useradd -u 10001 -m pet && mkdir -p /data && chown pet /data
ENV PYTHONUNBUFFERED=1 PYTHONDONTWRITEBYTECODE=1 PORT=8080 DATA_DIR=/data HF_HOME=/data/models
USER pet
VOLUME /data
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=5s --start-period=20s CMD python -c "import urllib.request as u;u.urlopen('http://127.0.0.1:8080/health',timeout=4)" || exit 1
CMD ["python", "server/app.py"]
