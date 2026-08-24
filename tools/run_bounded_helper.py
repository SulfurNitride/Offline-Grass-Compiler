#!/usr/bin/env python3
"""Run one helper while retaining bounded stdout/stderr.

The helper itself is the tracked child of the lifecycle shell.  Its command
therefore keeps the normal Proton environment and filesystem behavior; only
the two output pipes are bounded here.  On overflow the affected pipe is
closed (letting a normal writer receive SIGPIPE) and the wrapper refuses with
status 125.  It never prints the command or environment.
"""

from __future__ import annotations

import argparse
import errno
import os
import selectors
import subprocess


MAX_LIMIT = 8192
REFUSAL_STATUS = 125


def bounded_fd(value: str) -> int:
    if not value.isdecimal():
        raise ValueError("output descriptor is malformed")
    fd = int(value, 10)
    if fd < 3 or fd > 1_048_575:
        raise ValueError("output descriptor is outside its bound")
    return fd


def bounded_limit(value: str) -> int:
    if not value.isdecimal():
        raise ValueError("output limit is malformed")
    limit = int(value, 10)
    if limit <= 0 or limit > MAX_LIMIT:
        raise ValueError("output limit is outside its bound")
    return limit


def write_all(fd: int, payload: bytes) -> None:
    offset = 0
    while offset < len(payload):
        try:
            count = os.write(fd, payload[offset:])
        except OSError as error:
            if error.errno == errno.EPIPE:
                raise ValueError("bounded output destination closed") from error
            raise
        if count <= 0:
            raise ValueError("bounded output write made no progress")
        offset += count


def run(command: list[str], stdout_fd: int, stderr_fd: int, limit: int) -> int:
    if not command:
        raise ValueError("bounded helper command is empty")
    child = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert child.stdout is not None and child.stderr is not None
    streams = {
        child.stdout.fileno(): (child.stdout, stdout_fd),
        child.stderr.fileno(): (child.stderr, stderr_fd),
    }
    selector = selectors.DefaultSelector()
    sizes = {child.stdout.fileno(): 0, child.stderr.fileno(): 0}
    overflow = False
    try:
        for fd, (stream, _) in streams.items():
            os.set_blocking(fd, False)
            selector.register(fd, selectors.EVENT_READ)
        while streams:
            for key, _ in selector.select(0.05):
                fd = key.fd
                try:
                    chunk = os.read(fd, min(4096, limit - sizes[fd] + 1))
                except BlockingIOError:
                    continue
                if not chunk:
                    selector.unregister(fd)
                    stream, _ = streams.pop(fd)
                    stream.close()
                    continue
                remaining = limit - sizes[fd]
                if len(chunk) > remaining:
                    overflow = True
                    if remaining > 0:
                        write_all(streams[fd][1], chunk[:remaining])
                        sizes[fd] += remaining
                    selector.unregister(fd)
                    stream, _ = streams.pop(fd)
                    stream.close()
                    continue
                write_all(streams[fd][1], chunk)
                sizes[fd] += len(chunk)
            # The lifecycle shell owns the outer timeout.  Keep draining
            # until both pipes reach EOF even when Popen has already exited:
            # a descendant may still hold an inherited pipe open.  Returning
            # here would make that descendant invisible to the outer exact
            # prefix cleanup boundary and could fabricate a clean result.
        status = child.wait()
        if overflow:
            return REFUSAL_STATUS
        if status < 0:
            return min(255, 128 + (-status))
        return min(255, status)
    finally:
        selector.close()
        for stream, _ in streams.values():
            stream.close()


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--stdout-fd", required=True)
    parser.add_argument("--stderr-fd", required=True)
    parser.add_argument("--limit", required=True)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    return parser


def main() -> int:
    args = build_parser().parse_args()
    command = list(args.command)
    if command and command[0] == "--":
        command.pop(0)
    return run(
        command,
        bounded_fd(args.stdout_fd),
        bounded_fd(args.stderr_fd),
        bounded_limit(args.limit),
    )


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"bounded helper refused: {error}", file=os.sys.stderr)
        raise SystemExit(REFUSAL_STATUS)
