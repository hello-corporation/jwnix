from contextlib import ExitStack, contextmanager
import os
from queue import SimpleQueue
import subprocess
import tempfile
import threading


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


@contextmanager
def host_relay(lord, record_status):
    with tempfile.TemporaryDirectory(prefix="jwnix-") as workdir, ExitStack() as resources:
        serial = os.path.join(workdir, "com2")
        os.mkfifo(serial + ".in", 0o600)
        os.mkfifo(serial + ".out", 0o600)
        reader = resources.enter_context(os.fdopen(os.open(serial + ".out", os.O_RDWR), "rb", buffering=0))
        writer = resources.enter_context(os.fdopen(os.open(serial + ".in", os.O_RDWR), "wb"))
        reports = SimpleQueue() if record_status else None
        threading.Thread(
            target=serve, args=(reader, writer, os.path.abspath(lord), workdir, reports), daemon=True,
        ).start()
        yield ["-chardev", f"pipe,id=lord,path={serial}", "-serial", "chardev:lord"], reports
