#!/usr/bin/env python3
"""AlGUI 远程构建/验证工具（通用版，不含任何主机或凭据信息）。

凭据一律从环境变量读，绝不落盘：
    ALGUI_SSH_HOST / ALGUI_SSH_PORT / ALGUI_SSH_USER / ALGUI_SSH_PW

用法:
    python tools/dev/remote.py exec "<shell command>"
    python tools/dev/remote.py put  <local> <remote>
    python tools/dev/remote.py get  <remote> <local>

需要 paramiko:  python -m pip install paramiko
"""
import os
import sys

import paramiko
# Windows 控制台默认 GBK：远端输出含 UTF-8 符号(✔) 会抛 UnicodeEncodeError，这里强制 UTF-8
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")
except Exception:
    pass

HOST = os.environ.get("ALGUI_SSH_HOST", "")
PORT = int(os.environ.get("ALGUI_SSH_PORT", "22"))
USER = os.environ.get("ALGUI_SSH_USER", "")


def connect() -> paramiko.SSHClient:
    if not (HOST and USER):
        raise SystemExit("请先设置 ALGUI_SSH_HOST / ALGUI_SSH_USER / ALGUI_SSH_PW")
    client = paramiko.SSHClient()
    client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    client.connect(HOST, port=PORT, username=USER,
                   password=os.environ.get("ALGUI_SSH_PW", ""),
                   timeout=25, banner_timeout=25, auth_timeout=25,
                   look_for_keys=False, allow_agent=False)
    return client


def do_exec(command: str) -> int:
    with connect() as client:
        _stdin, stdout, stderr = client.exec_command(command, timeout=1800)
        out = stdout.read().decode("utf-8", "replace")
        err = stderr.read().decode("utf-8", "replace")
        code = stdout.channel.recv_exit_status()
        if out:
            sys.stdout.write(out)
        if err:
            sys.stdout.write("\n--- stderr ---\n" + err)
        sys.stdout.write(f"\n--- exit code: {code} ---\n")
        return code


def do_put(local: str, remote: str) -> int:
    with connect() as client, client.open_sftp() as sftp:
        sftp.put(local, remote)
    print(f"uploaded {local} -> {remote}")
    return 0


def do_get(remote: str, local: str) -> int:
    with connect() as client, client.open_sftp() as sftp:
        sftp.get(remote, local)
    print(f"downloaded {remote} -> {local}")
    return 0


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    action = sys.argv[1]
    if action == "exec" and len(sys.argv) >= 3:
        return do_exec(sys.argv[2])
    if action == "put" and len(sys.argv) >= 4:
        return do_put(sys.argv[2], sys.argv[3])
    if action == "get" and len(sys.argv) >= 4:
        return do_get(sys.argv[2], sys.argv[3])
    print(__doc__)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
