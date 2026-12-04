import errno
import fcntl
import os
import select
import signal
import struct
import sys
import termios
import time

IDLE = 0.12
STEP_LIMIT = 20.0
EXIT_LIMIT = 5.0


def decode(text):
    out = bytearray()
    data = text.encode("utf-8", "surrogateescape")
    i = 0
    n = len(data)
    simple = {ord("r"): 13, ord("n"): 10, ord("t"): 9, ord("e"): 27, ord("a"): 7, ord("b"): 8, ord("\\"): 92}
    while i < n:
        c = data[i]
        if c != 92 or i + 1 >= n:
            out.append(c)
            i += 1
            continue
        d = data[i + 1]
        if 48 <= d <= 55:
            j = i + 1
            v = 0
            while j < n and j < i + 4 and 48 <= data[j] <= 55:
                v = v * 8 + data[j] - 48
                j += 1
            out.append(v & 255)
            i = j
        elif d == ord("x") and i + 3 < n and all(chr(b) in "0123456789abcdefABCDEF" for b in data[i + 2:i + 4]):
            out.append(int(data[i + 2:i + 4].decode(), 16))
            i += 4
        elif d in simple:
            out.append(simple[d])
            i += 2
        else:
            out.append(c)
            i += 1
    return bytes(out)


def foreground(fd, pid):
    try:
        return os.tcgetpgrp(fd) == pid
    except OSError:
        return True


def pump(fd, pid, sink, limit):
    start = time.monotonic()
    last = start
    while True:
        now = time.monotonic()
        if now - start > limit:
            return True
        try:
            ready, _, _ = select.select([fd], [], [], 0.04)
        except InterruptedError:
            continue
        except (OSError, ValueError):
            return False
        if ready:
            try:
                chunk = os.read(fd, 65536)
            except OSError as e:
                if e.errno == errno.EIO:
                    return False
                raise
            if not chunk:
                return False
            sink.write(chunk)
            sink.flush()
            last = time.monotonic()
        elif time.monotonic() - last >= IDLE and foreground(fd, pid):
            return True


def env_int(name, default):
    raw = os.environ.get(name, str(default))
    try:
        value = int(raw)
    except ValueError:
        sys.stderr.write("ptydrive: %s must be a positive integer, got %r\n" % (name, raw))
        return None
    if value <= 0 or value > 65535:
        sys.stderr.write("ptydrive: %s must be a positive integer, got %r\n" % (name, raw))
        return None
    return value


def send(fd, data):
    view = memoryview(data)
    while view:
        try:
            written = os.write(fd, view)
        except InterruptedError:
            continue
        except OSError:
            return False
        view = view[written:]
    return True


def reap(pid, flags):
    try:
        return os.waitpid(pid, flags)
    except InterruptedError:
        return 0, 0
    except ChildProcessError:
        return pid, 0


def finish(fd, pid, alive, sink):
    deadline = time.monotonic() + EXIT_LIMIT
    status = None
    while time.monotonic() < deadline:
        if alive:
            alive = pump(fd, pid, sink, 0.2)
        done, st = reap(pid, os.WNOHANG)
        if done:
            status = st
            break
        if not alive:
            time.sleep(0.02)
    if status is None:
        try:
            os.kill(pid, signal.SIGKILL)
        except OSError:
            pass
        reap(pid, 0)
        return 124
    if os.WIFEXITED(status):
        return os.WEXITSTATUS(status)
    if os.WIFSIGNALED(status):
        return 128 + os.WTERMSIG(status)
    return 1


def drain(fd, sink):
    while True:
        try:
            ready, _, _ = select.select([fd], [], [], 0.05)
            if not ready:
                break
            chunk = os.read(fd, 65536)
            if not chunk:
                break
            sink.write(chunk)
        except OSError:
            break
    sink.flush()


def main():
    if len(sys.argv) < 2:
        sys.stderr.write("usage: ptydrive.py PROGRAM [INPUT...]\n")
        return 2
    prog = sys.argv[1]
    inputs = [decode(a) for a in sys.argv[2:]]
    cols = env_int("PTY_COLS", 80)
    rows = env_int("PTY_ROWS", 24)
    if cols is None or rows is None:
        return 2

    try:
        pid, fd = os.forkpty()
    except OSError as e:
        sys.stderr.write("ptydrive: cannot allocate a terminal: %s\n" % e.strerror)
        return 2
    if pid == 0:
        code = 127
        try:
            os.execv(prog, [prog])
        except OSError as e:
            sys.stderr.write("ptydrive: cannot run %s: %s\n" % (prog, e.strerror))
        except Exception as e:
            sys.stderr.write("ptydrive: cannot run %s: %s\n" % (prog, e))
        os._exit(code)

    sink = sys.stdout.buffer
    code = 1
    try:
        try:
            fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
        except OSError as e:
            sys.stderr.write("ptydrive: cannot set the window size: %s\n" % e.strerror)
        alive = pump(fd, pid, sink, STEP_LIMIT)
        for data in inputs:
            if not alive:
                break
            if not send(fd, data):
                break
            alive = pump(fd, pid, sink, STEP_LIMIT)
        code = finish(fd, pid, alive, sink)
        drain(fd, sink)
    except BrokenPipeError:
        code = 141
    except KeyboardInterrupt:
        code = 130
    finally:
        try:
            os.kill(pid, signal.SIGKILL)
        except OSError:
            pass
        reap(pid, os.WNOHANG)
        try:
            os.close(fd)
        except OSError:
            pass
    return code


if __name__ == "__main__":
    sys.exit(main())
