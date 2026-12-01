import codecs
import fcntl
import os
import pty
import select
import struct
import signal
import sys
import termios
import time


def drain(fd, quiet):
    out = b""
    while True:
        r, _, _ = select.select([fd], [], [], quiet)
        if not r:
            return out
        try:
            data = os.read(fd, 4096)
        except OSError:
            return out
        if not data:
            return out
        out += data


def main():
    binary = sys.argv[1]
    steps = [codecs.escape_decode(os.fsencode(a))[0] for a in sys.argv[2:]]
    signal.alarm(30)
    os.environ["TERM"] = "xterm"
    pid, fd = pty.fork()
    if pid == 0:
        os.execv(binary, [binary])
    cols = int(os.environ.get("PTY_COLS", "0"))
    if cols:
        fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 24, cols, 0, 0))
    out = drain(fd, 0.4)
    for s in steps:
        os.write(fd, s)
        out += drain(fd, 0.4)
    deadline = time.time() + 5
    status = None
    while time.time() < deadline:
        done, st = os.waitpid(pid, os.WNOHANG)
        if done:
            status = st
            break
        out += drain(fd, 0.1)
    if status is None:
        os.kill(pid, signal.SIGKILL)
        os.waitpid(pid, 0)
    sys.stdout.write(out.decode("utf-8", "replace"))


main()
