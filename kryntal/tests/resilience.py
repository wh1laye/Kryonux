import fcntl
import os
import select
import signal
import struct
import subprocess
import sys
import termios
import time

BIN = os.path.abspath(sys.argv[1])
FAILS = 0
N = 0


def check(name, cond):
    global FAILS, N
    N += 1
    if cond:
        print("ok   " + name)
    else:
        FAILS += 1
        print("FAIL " + name)


def fd_count(pid):
    return len(os.listdir("/proc/%d/fd" % pid))


def rss_kb(pid):
    with open("/proc/%d/status" % pid) as f:
        for line in f:
            if line.startswith("VmRSS:"):
                return int(line.split()[1])
    return 0


def long_session():
    lines = []
    for i in range(600):
        k = i % 5
        if k == 0:
            lines.append("echo line%d | cat | wc -c > /dev/null" % i)
        elif k == 1:
            lines.append("(echo sub%d; true) > /dev/null" % i)
        elif k == 2:
            lines.append("X%d=v%d" % (i % 20, i))
        elif k == 3:
            lines.append("echo a | cat | cat | cat > /dev/null")
        else:
            lines.append("false")
    p = subprocess.Popen([BIN], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    os.set_blocking(p.stdout.fileno(), False)
    samples = []
    out = b""
    for i, ln in enumerate(lines):
        p.stdin.write(ln.encode() + b"\n")
        p.stdin.flush()
        if i in (99, 599):
            time.sleep(0.4)
            samples.append((fd_count(p.pid), rss_kb(p.pid)))
        r, _, _ = select.select([p.stdout], [], [], 0)
        if r:
            try:
                out += p.stdout.read(65536) or b""
            except BlockingIOError:
                pass
    p.stdin.write(b"echo session-done\nexit\n")
    p.stdin.flush()
    p.stdin.close()
    deadline = time.time() + 20
    while p.poll() is None and time.time() < deadline:
        r, _, _ = select.select([p.stdout], [], [], 0.2)
        if r:
            try:
                out += p.stdout.read(65536) or b""
            except BlockingIOError:
                pass
    try:
        out += p.stdout.read() or b""
    except (BlockingIOError, ValueError):
        pass
    if p.poll() is None:
        p.kill()
    check("600 mixed commands finish", b"session-done" in out and p.returncode == 0)
    check("no descriptor leak over 500 commands", samples[1][0] <= samples[0][0])
    check("memory stays flat over 500 commands", samples[1][1] - samples[0][1] < 2048)


def pty_run(term, steps, size=(24, 80)):
    pid, fd = os.forkpty()
    if pid == 0:
        env = dict(os.environ)
        if term is None:
            env.pop("TERM", None)
        else:
            env["TERM"] = term
        os.execve(BIN, [BIN], env)
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", size[0], size[1], 0, 0))
    out = b""

    def pump(t):
        nonlocal out
        end = time.time() + t
        while time.time() < end:
            r, _, _ = select.select([fd], [], [], 0.05)
            if r:
                try:
                    d = os.read(fd, 65536)
                except OSError:
                    return
                if not d:
                    return
                out += d

    pump(0.4)
    for s in steps:
        if callable(s):
            s(pid, fd)
        else:
            os.write(fd, s)
        pump(0.25)
    os.write(fd, b"\x04")
    pump(0.5)
    alive = True
    for _ in range(40):
        try:
            r, _ = os.waitpid(pid, os.WNOHANG)
        except ChildProcessError:
            alive = False
            break
        if r:
            alive = False
            break
        time.sleep(0.1)
    if alive:
        os.kill(pid, signal.SIGKILL)
        os.waitpid(pid, 0)
    return out, not alive


def resize(rows, cols):
    def f(pid, fd):
        fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
        os.kill(pid, signal.SIGWINCH)
    return f


def terms():
    for t in ("dumb", "linux", "vt100", "xterm", "xterm-256color", "screen", "nonexistent-term", "", "x" * 300, None):
        out, done = pty_run(t, [b"echo term-ok\r"])
        check("TERM=%s works" % ("<unset>" if t is None else (t[:12] or "<empty>")), b"term-ok" in out and done)


def winch():
    steps = [b"echo before\r"]
    for i in range(60):
        steps.append(resize(2 + i % 40, 1 + (i * 7) % 200))
    steps += [resize(1, 1), resize(0, 0), resize(65535, 65535), resize(24, 80), b"echo after-winch\r"]
    out, done = pty_run("xterm-256color", steps)
    check("a burst of window resizes keeps the shell alive", b"after-winch" in out and done)
    steps = [b"echo abc"] + [resize(5, 3 + i % 5) for i in range(30)] + [b"\r"]
    out, done = pty_run("xterm", steps, (24, 10))
    check("resizing while typing does not break the line", b"abc" in out and done)
    out, done = pty_run("xterm", [b"echo x\r", resize(3, 5), b"echo tiny-ok\r"], (1, 1))
    check("a 1x1 terminal works", b"tiny-ok" in out and done)


long_session()
terms()
winch()
print("tests/resilience.py: %d tests, %d failed" % (N, FAILS))
sys.exit(1 if FAILS else 0)
