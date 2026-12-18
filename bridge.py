"""Single-project T3 bridge. Bind exclusively to a Tailscale IPv4 address."""
import argparse
import hmac
import ipaddress
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import socketserver
import subprocess
import textwrap

NETWORK = ipaddress.ip_network("100.64.0.0/10")


def display(value):
    clean = "".join(c if " " <= c <= "~" or c == "\n" else "?" for c in value)
    return "\n".join(row for line in clean.split("\n")
                     for row in (textwrap.wrap(line, 48) or [""]))


def dispatch(request, cli, writable):
    if request.startswith("send ") and not writable:
        return "Read-only. Enable --send on the host."
    threads = cli("list")
    if request == "list":
        return "\n".join(t["threadId"] + " " + display(t["title"]).split("\n")[0][:36]
                         for t in threads[:32]) or "No threads in this project."
    op, _, args = request.partition(" ")
    tid, _, body = args.partition(" ")
    if not re.fullmatch("[a-f0-9-]{36}", tid) or not any(
            t["threadId"] == tid for t in threads):
        return "Unknown thread. Refresh list."
    if op == "send" and body.strip():
        cli("send", tid, "-", message=body)
        return "Submitted. Press Y to reload."
    if op != "show":
        return "Invalid request."
    result = cli("show", tid, "--messages", "8")
    rows = [display(result["thread"]["status"])]
    for m in result["messages"]:
        rows.append(display(m["role"].upper() + "\n" + m["text"]))
    if result.get("error"):
        rows.append(display(str(result["error"])))
    return "\n\n".join(rows)[-12000:]


class Handler(socketserver.StreamRequestHandler):
    timeout = 15

    def handle(self):
        if ipaddress.ip_address(self.client_address[0]) not in NETWORK:
            return
        line = self.rfile.readline(1024)
        token, _, request = line.rstrip(b"\n").partition(b" ")
        if not line.endswith(b"\n") or not hmac.compare_digest(token, self.server.token):
            reply = "Check your device key."
        else:
            try:
                reply = dispatch(request.decode(), self.server.cli, self.server.writable)
            except Exception as exc:
                print("Bridge error:", type(exc).__name__, flush=True)
                reply = "Host error. Check T3 before retrying."
        data = reply.encode("ascii", "replace")
        self.wfile.write(len(data).to_bytes(4, "big") + data)


def make_cli(project, base):
    exe = shutil.which("t3")
    if not exe:
        raise SystemExit("Install the T3 CLI first.")

    def cli(*args, message=None):
        cmd = [exe, "thread", *args, "--json"]
        # Keep user text off the command line, including on Windows.
        env = dict(os.environ, T3CODE_HOME=str(base)) if base else None
        if base:
            cmd.extend(["--base-dir", str(base)])
        result = subprocess.run(cmd, cwd=project, input=message, env=env,
                                capture_output=True, encoding="utf-8", timeout=35, check=True)
        return json.loads(result.stdout)
    return cli


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("--base-dir", type=Path)
    parser.add_argument("--send", action="store_true")
    parser.add_argument("--port", type=int, default=7333)
    parser.add_argument("--name", default="Desktop")
    opts = parser.parse_args()
    if not re.fullmatch("[a-zA-Z0-9_-]{1,14}", opts.name):
        parser.error("Use a short name without spaces.")
    host = subprocess.check_output(["tailscale", "ip", "-4"], text=True).strip()
    if ipaddress.ip_address(host) not in NETWORK:
        parser.error("Tailscale IPv4 required.")
    cli = make_cli(opts.project.resolve(), opts.base_dir.resolve() if opts.base_dir else None)
    print(len(cli("list")), "threads found")
    folder = Path.home() / ".t3ds"
    folder.mkdir(mode=0o700, exist_ok=True)
    file = folder / (opts.name + ".cfg")
    if not file.exists():
        with file.open("x") as f:
            file.chmod(0o600)
            f.write(f"{opts.name} {host} {opts.port} {secrets.token_hex(32)}\n")
    name, ip, port, key = file.read_text().split()
    if (name, ip, port) != (opts.name, host, str(opts.port)) or not re.fullmatch("[a-f0-9]{64}", key):
        parser.error("Profile mismatch. Use a new --name.")
    with socketserver.TCPServer((host, opts.port), Handler) as server:
        server.token = key.encode()
        server.cli = cli
        server.writable = opts.send
        print("Copy this private profile to the SD card:", file, flush=True)
        server.serve_forever()


if __name__ == "__main__":
    main()

