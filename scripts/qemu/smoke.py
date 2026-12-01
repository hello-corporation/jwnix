import argparse
from contextlib import ExitStack
import os
from queue import Empty, SimpleQueue
import select
import shutil
import subprocess
import tempfile
import threading
import time


def exactly(stream, size):
    result = bytearray()
    while len(result) < size:
        chunk = stream.read(size - len(result))
        if not chunk:
            raise EOFError("guest closed COM2")
        result.extend(chunk)
    return bytes(result)


def serve(reader, writer, lord, workdir, reports):
    try:
        while exactly(reader, 4) == b"JWL1":
            size = int.from_bytes(exactly(reader, 2), "big")
            if not 0 < size <= 8192:
                return
            request = exactly(reader, size)
            writer.write(b"L")
            writer.flush()
            env = os.environ.copy()
            env.pop("LORD_PROGRAM", None)
            env.pop("NSH_PROGRAM", None)
            try:
                result = subprocess.run(
                    [lord, "--permission", "text"],
                    input=request,
                    capture_output=True,
                    cwd=workdir,
                    env=env,
                    timeout=120,
                )
                status = result.returncode if result.returncode >= 0 else 128 - result.returncode
                output, errors = result.stdout[:8192], result.stderr[-8192:]
            except (OSError, subprocess.TimeoutExpired) as error:
                status, output, errors = 1, b"", f"lord: {error}\n".encode()
            if reports is not None:
                reports.put(status)
            writer.write(bytes([status]))
            for stream in (output, errors):
                writer.write(len(stream).to_bytes(2, "big") + stream)
            writer.flush()
    except (OSError, EOFError):
        return


class Console:
    def __init__(self, process):
        self.process = process
        self.pending = b""

    def read_to(self, marker, timeout=10):
        fd = self.process.stdout.fileno()
        deadline = time.monotonic() + timeout
        while marker not in self.pending:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not select.select([fd], [], [], remaining)[0]:
                raise RuntimeError(f"Timed out waiting for {marker!r}: {self.pending!r}")
            data = os.read(fd, 4096)
            if not data:
                raise RuntimeError(f"QEMU console closed: {self.pending!r}")
            self.pending += data.replace(b"\r", b"")
        end = self.pending.index(marker) + len(marker)
        output, self.pending = self.pending[:end], self.pending[end:]
        return output

    def command(self, command, expected, timeout=10):
        self.process.stdin.write(command + b"\n")
        self.process.stdin.flush()
        output = self.read_to(b"@ ", timeout)
        if expected and expected not in output:
            raise RuntimeError(f"{command!r}: expected {expected!r}, got {output!r}")
        return output


def check(console, reports, generate):
    console.read_to(b"@ ")
    console.process.stdin.write(b"ec\x0c")
    console.process.stdin.flush()
    console.read_to(b"\x1b[2J\x1b[H@ ec")
    console.command(b"\tpass-pipe | cat", b"ho pass-pipe | cat\npass-pipe\n")
    console.command(b"echo pass-file > /tmp/novel-file", None)
    console.command(b"cat /tmp/nov\t", b"/tmp/novel-file \npass-file\n")
    console.command(b"mkdir /tmp/custom", None)
    console.command(b"mkdir /tmp/custom/subdir", None)
    console.command(b"echo ordinary > /tmp/custom/subfile", None)
    console.command(b"cd /tmp/custom/su\t", b"cd /tmp/custom/subdir/\n")
    console.command(b"pwd", b"\n/tmp/custom/subdir\n")
    console.command(b"cat /etc/path", b"\n/bin\n")
    console.command(b'PATH="/tmp/custom:$PATH"', None)
    console.command(b'echo "$PATH"', b"\n/tmp/custom:/bin\n")

    for version in (b"cc-first", b"cc-rebuilt"):
        source = b'int main() { puts("' + version + b'"); return 0; }'
        console.command(b"echo '" + source + b"' > /tmp/probe.c", None)
        console.command(b"cc /tmp/probe.c -o /tmp/custom/scope-check", None)
        console.command(b"scope-che\t", b"scope-check \n" + version + b"\n")
    console.command(b"echo /tmp/custom > /etc/path", None)
    console.command(b"echo /bin >> /etc/path", None)
    console.process.stdin.write(b"\x04")
    console.process.stdin.flush()
    console.read_to(b"@ ")
    console.command(b"scope-check", b"\ncc-rebuilt\n")
    console.command(b"sh -c 'echo argv-forwarded | cat'", b"\nargv-forwarded\n")
    console.command(b"world", b"\n/\n")
    console.command(b"universe bin/sh", b"\n/bin/sh\n")
    console.command(b"place / nsh", b"\n/src/nsh\n")
    console.command(b"name lord", b"\n/bin/lord\n")
    console.command(b"mkdir /tmp/etc", None)
    console.command(b"echo first > /etc/hello", None)
    console.command(b"echo second > /tmp/etc/hello", None)
    console.command(b"echo /tmp >> /etc/worlds", None)
    console.command(b"universe etc/hello", b"\n/etc/hello\n/tmp/etc/hello\n")
    print("jwnix: Ctrl-L, pipes, redirection, completion, PATH startup and ordered name lookup passed", flush=True)

    console.command(b"cd /src/nsh", None)
    source = b'int main() { puts("native-sh"); return run("/lib/sh/core"); }'
    console.command(b"echo '" + source + b"' > src/main.c", None)
    console.command(b"make", b"\ncc -o dst/bin/sh src/main.c\n")
    console.command(b"ls dst/bin", b"\nsh\n")
    console.command(b"make install", b"\ncat dst/bin/sh > /bin/sh\n")
    console.command(b"sh -c 'echo installed-shell | cat'", b"\nnative-sh\ninstalled-shell\n")
    console.process.stdin.write(b"\x04")
    console.process.stdin.flush()
    console.read_to(b"\nnative-sh\n@ ")
    print("jwnix: native cc, make and install replaced /bin/sh and the next console ran it", flush=True)

    if reports is not None:
        output = console.command(b"echo Reply with exactly JWNIX-LORD-OK | lord", None, 140)
        body = output.split(b"\n", 1)[-1]
        try:
            status = reports.get_nowait()
        except Empty:
            status = None
        if status != 0 or b"JWNIX-LORD-OK" not in body.splitlines():
            raise RuntimeError(f"jwnix: host lord relay failed: {body!r}")
        print("jwnix: lord reply received over COM2", flush=True)
        if generate:
            console.command(b"echo puts generated-sh >> gen", None)
            console.command(b"make src", b"cat /tmp/nsh.c > src/main.c\n", 140)
            console.command(b"make install", b"cat dst/bin/sh > /bin/sh\n")
            console.command(b"sh -c 'echo generated-shell'", b"\ngenerated-sh\ngenerated-shell\n")
            print("jwnix: make src regenerated C over COM2 and the guest built and installed it", flush=True)
    else:
        console.command(b"echo independent-check | lord", b"lord: COM2 host relay unavailable\n")
        print("jwnix: independent ISO boot confirmed that lord needs a provider transport", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("qemu")
    parser.add_argument("iso")
    parser.add_argument("--lord")
    parser.add_argument("--interactive", action="store_true")
    parser.add_argument("--generate", action="store_true")
    args = parser.parse_args()
    if args.generate and not args.lord:
        parser.error("--generate requires --lord")
    lord = shutil.which(args.lord) if args.lord else None
    if args.lord and not lord:
        parser.exit(1, f"Host lord executable not found: {args.lord}\n")
    qemu = [
        args.qemu, "-cdrom", args.iso, "-boot", "order=d", "-display", "none",
        "-monitor", "none", "-serial", "stdio", "-nic", "none",
    ]
    try:
        with tempfile.TemporaryDirectory(prefix="jwnix-") as temporary:
            with ExitStack() as resources:
                reports = None
                if lord:
                    serial = os.path.join(temporary, "com2")
                    os.mkfifo(serial + ".in", 0o600)
                    os.mkfifo(serial + ".out", 0o600)
                    reader = resources.enter_context(os.fdopen(os.open(serial + ".out", os.O_RDWR), "rb", buffering=0))
                    writer = resources.enter_context(os.fdopen(os.open(serial + ".in", os.O_RDWR), "wb"))
                    if not args.interactive:
                        reports = SimpleQueue()
                    threading.Thread(
                        target=serve, args=(reader, writer, os.path.abspath(lord), temporary, reports), daemon=True,
                    ).start()
                    qemu += ["-chardev", f"pipe,id=lord,path={serial}", "-serial", "chardev:lord"]
                if args.interactive:
                    return subprocess.run(qemu).returncode
                with subprocess.Popen(qemu, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
                    try:
                        check(Console(process), reports, args.generate)
                    finally:
                        process.terminate()
                        try:
                            process.wait(timeout=3)
                        except subprocess.TimeoutExpired:
                            process.kill()
    except (OSError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    raise SystemExit(main())
