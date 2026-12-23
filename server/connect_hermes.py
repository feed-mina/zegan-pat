"""헤르메스 컨테이너 안에서 도는 작은 프로그램 (install.sh 가 넣어 준다). 서버 안에서 말 걸 수 있는 창구를 켠다.

  .env         API_SERVER_ENABLED / HOST / KEY 를 적는다. 이미 있는 열쇠는 그대로 쓴다.
  config.yaml  이 창구로 들어온 말에는 웹 검색·기억·할 일 도구만 주고, 서버 명령을 실행하는 도구는 주지 않는다.
바꾸기 전 파일은 <이름>.before-jaegan 으로 남긴다. "off" 를 붙여 실행하면 여기서 바꾼 줄만 되돌린다. 마지막 줄에 KEY=<열쇠> 를 찍는다(install.sh 만 읽는다).
"""
import os
import re
import secrets
import shutil
import sys
from pathlib import Path

TOOLS = "[web, memory, todo]"


def env_text(text, key):
    want = {"API_SERVER_ENABLED": "true", "API_SERVER_HOST": "0.0.0.0", "API_SERVER_KEY": key}
    lines = [ln for ln in text.splitlines() if not re.match(r"\s*(export\s+)?(%s)\s*=" % "|".join(want), ln)]
    return "\n".join(lines + ["%s=%s" % kv for kv in want.items()]) + "\n"


def env_off(text, before):
    """우리가 적은 API_SERVER 줄만 연결 전 값으로 되돌린다. 그 사이 바뀐 다른 줄은 건드리지 않는다."""
    mine = re.compile(r"\s*(export\s+)?API_SERVER_(ENABLED|HOST|KEY)\s*=")
    return "\n".join([ln for ln in text.splitlines() if not mine.match(ln)] + [ln for ln in before.splitlines() if mine.match(ln)]) + "\n"


def config_off(text, before):
    if re.search(r"^\s+[\"']?api_server[\"']?\s*:", before, flags=re.M):
        return text
    text = re.sub(r"^\s+api_server: %s\n" % re.escape(TOOLS), "", text, count=1, flags=re.M)
    return re.sub(r"^platform_toolsets:\n(?=\S|\Z)", "", text, flags=re.M)


def old_key(text):
    found = re.findall(r"^\s*(?:export\s+)?API_SERVER_KEY\s*=\s*(.*?)\s*$", text, flags=re.M)
    key = found[-1].strip("\"'") if found else ""
    return key if re.fullmatch(r"[A-Za-z0-9._~+/=-]{16,}", key) else ""


def config_text(text):
    """platform_toolsets 에 api_server 줄을 넣는다. 이미 있으면 그대로 두고, 모양을 모르겠으면 None."""
    lines = text.splitlines()
    at = [i for i, ln in enumerate(lines) if re.match(r"platform_toolsets\s*:", ln)]
    if not at:
        return text.rstrip("\n") + ("\n\n" if text.strip() else "") + "platform_toolsets:\n  api_server: %s\n" % TOOLS
    head = re.sub(r"\s+#.*$", "", lines[at[0]]).split(":", 1)[1].strip()
    if len(at) > 1 or head not in ("", "{}"):
        return None
    block = []
    for ln in lines[at[0] + 1:]:
        if ln.strip() and not ln.startswith((" ", "\t", "#", "-")):
            break
        block.append(ln)
    if any(re.match(r"\s+[\"']?api_server[\"']?\s*:", ln) for ln in block):
        return text
    pad = next((re.match(r"\s+", ln).group() for ln in block if re.match(r"\s+[^\s#]", ln)), "  ")
    lines[at[0]] = "platform_toolsets:"
    lines.insert(at[0] + 1, "%sapi_server: %s" % (pad, TOOLS))
    return "\n".join(lines) + "\n"


def write(path, text):
    if path.exists():
        if path.read_text(encoding="utf-8") == text:
            return
        keep = path.with_name(path.name + ".before-jaegan")
        if not keep.exists():
            shutil.copy2(path, keep)
            shutil.chown(keep, path.stat().st_uid, path.stat().st_gid)
        path.write_text(text, encoding="utf-8")          # 같은 파일에 덮어써서 주인과 권한을 지킨다
    else:
        path.write_text(text, encoding="utf-8")
        path.chmod(0o600)
        shutil.chown(path, path.parent.stat().st_uid, path.parent.stat().st_gid)


def main():
    home = next((Path(p) for p in (os.environ.get("HERMES_HOME"), "/opt/data", str(Path.home() / ".hermes")) if p and (Path(p) / "config.yaml").exists()), None)
    if home is None:
        sys.exit("헤르메스 설정 폴더를 찾지 못했어요.")
    env, conf = home / ".env", home / "config.yaml"
    if sys.argv[-1] == "off":
        for path, undo in ((env, env_off), (conf, config_off)):
            keep = path.with_name(path.name + ".before-jaegan")
            if path.exists():
                path.write_text(undo(path.read_text(encoding="utf-8"), keep.read_text(encoding="utf-8") if keep.exists() else ""), encoding="utf-8")
                keep.unlink(missing_ok=True)
        print("OFF")
        return
    before = env.read_text(encoding="utf-8") if env.exists() else ""
    new_conf = config_text(conf.read_text(encoding="utf-8"))
    if new_conf is None:
        sys.exit("config.yaml 의 platform_toolsets 모양을 몰라서 아무것도 바꾸지 않았어요.")
    key = old_key(before) or secrets.token_hex(32)
    write(conf, new_conf)                                # 도구를 줄이는 것이 먼저, 창구를 여는 것이 나중
    write(env, env_text(before, key))
    print("KEY=" + key)


if __name__ == "__main__":
    main()
