#!/usr/bin/env python3
"""CLI regression tests for fail-closed ARM kernel architecture detection."""
import gzip
import pathlib
import subprocess
import sys
import tempfile


def run(tool: str, path: pathlib.Path, expected: str, status: int = 0) -> None:
    result = subprocess.run([tool, "detect-arch", str(path)], text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert result.returncode == status, (result.returncode, result.stdout, result.stderr)
    assert result.stdout.strip() == expected, (result.stdout, expected)


def run_kpimg(tool: str, path: pathlib.Path, expected: str, status: int = 0) -> None:
    result = subprocess.run([tool, "detect-kpimg-arch", str(path)], text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert result.returncode == status, (result.returncode, result.stdout, result.stderr)
    assert result.stdout.strip() == expected, (result.stdout, expected)


def make_kpimg(flags: int) -> bytes:
    payload = bytearray(64)
    payload[:6] = b"KP1158"
    payload[16:24] = flags.to_bytes(8, "little")
    return bytes(payload)


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit("usage: detect_arch_cli_test.py <kptools>")
    tool = sys.argv[1]
    with tempfile.TemporaryDirectory() as temp:
        root = pathlib.Path(temp)
        arm32 = bytearray(128)
        arm32[0x24:0x28] = bytes((0x18, 0x28, 0x6f, 0x01))
        (root / "arm32-zimage").write_bytes(arm32)
        run(tool, root / "arm32-zimage", "arm32")

        arm64 = bytearray(128)
        arm64[0x38:0x3c] = b"ARM" + bytes((0x64,))
        (root / "arm64-image").write_bytes(arm64)
        run(tool, root / "arm64-image", "arm64")

        (root / "unknown").write_bytes(b"not a recognized Linux ARM image")
        run(tool, root / "unknown", "unknown", 2)

        (root / "truncated-arm64").write_bytes(arm64[:0x3b])
        run(tool, root / "truncated-arm64", "unknown", 2)

        # Realistic Android boot images commonly store the kernel as gzip.
        (root / "arm64-gzip").write_bytes(gzip.compress(bytes(arm64)))
        run(tool, root / "arm64-gzip", "arm64")
        (root / "arm32-gzip").write_bytes(gzip.compress(bytes(arm32)))
        run(tool, root / "arm32-gzip", "arm32")

        compressed = gzip.compress(bytes(arm64))
        (root / "truncated-gzip").write_bytes(compressed[:-5])
        run(tool, root / "truncated-gzip", "unknown", 2)
        (root / "corrupt-gzip").write_bytes(compressed[:-8] + b"BADCRC!!")
        run(tool, root / "corrupt-gzip", "unknown", 2)
        (root / "unknown-gzip").write_bytes(gzip.compress(b"not a Linux ARM kernel"))
        run(tool, root / "unknown-gzip", "unknown", 2)

        (root / "kpimg-arm64").write_bytes(make_kpimg(0))
        run_kpimg(tool, root / "kpimg-arm64", "arm64")
        (root / "kpimg-arm32").write_bytes(make_kpimg(1 << 3))
        run_kpimg(tool, root / "kpimg-arm32", "arm32")
        (root / "kpimg-x86").write_bytes(make_kpimg(1 << 2))
        run_kpimg(tool, root / "kpimg-x86", "unknown", 2)
        (root / "kpimg-conflict").write_bytes(make_kpimg((1 << 2) | (1 << 3)))
        run_kpimg(tool, root / "kpimg-conflict", "unknown", 2)
        (root / "kpimg-truncated").write_bytes(make_kpimg(0)[:32])
        run_kpimg(tool, root / "kpimg-truncated", "unknown", 2)


if __name__ == "__main__":
    main()
