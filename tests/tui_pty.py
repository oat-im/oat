#!/usr/bin/env python3
"""Runs a tui::Application program on a pseudo-terminal and checks that it
draws, quits on a key, and restores the terminal, also when killed.

  tui_pty.py <program> [args...]
"""
import fcntl, os, pty, select, signal, struct, sys, termios, time

ENTER, LEAVE = b"\x1b[?1049h", b"\x1b[?1049l"


def run(argv, end):
    pid, fd = pty.fork()
    if pid == 0:
        os.environ["TERM"] = "xterm-256color"
        os.execv(argv[0], argv)
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 40, 120, 0, 0))
    os.kill(pid, signal.SIGWINCH)
    out, answered, ended, deadline = b"", False, False, time.time() + 20
    while time.time() < deadline:
        if select.select([fd], [], [], 0.05)[0]:
            try:
                chunk = os.read(fd, 65536)
            except OSError:
                break
            if not chunk:
                break
            out += chunk
        if not answered and b"\x1b[c" in out:
            os.write(fd, b"\x1b[?62;4c")  # device attributes: ends the detection
            answered = True
        if answered and not ended and len(out) > 2000:
            raw = not termios.tcgetattr(fd)[3] & termios.ICANON
            end(pid, fd)
            ended = True
    _, status = os.waitpid(pid, 0)
    try:
        cooked = ended and bool(termios.tcgetattr(fd)[3] & termios.ICANON)
    except termios.error:  # the pty closed when the program exited
        cooked = ended
    return out, status, raw if ended else False, cooked


def check(name, ok):
    print(("ok   " if ok else "FAIL ") + name)
    return ok


def main():
    argv = sys.argv[1:]
    good = True
    out, status, raw, cooked = run(argv, lambda pid, fd: os.write(fd, b"q"))
    good &= check("enters the alternate screen", ENTER in out)
    good &= check("input is raw while it runs", raw)
    good &= check("q quits with status 0", os.WIFEXITED(status) and os.WEXITSTATUS(status) == 0)
    good &= check("leaves the alternate screen", out.rfind(LEAVE) > out.rfind(ENTER))
    good &= check("line editing is back", cooked)

    out, status, _, cooked = run(argv, lambda pid, fd: os.kill(pid, signal.SIGTERM))
    good &= check("SIGTERM ends it by that signal", os.WIFSIGNALED(status) and os.WTERMSIG(status) == signal.SIGTERM)
    good &= check("and the terminal is restored", out.rfind(LEAVE) > out.rfind(ENTER) and cooked)
    sys.exit(0 if good else 1)


main()
