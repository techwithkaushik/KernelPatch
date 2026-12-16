#!/usr/bin/env python3
"""CLI regression tests for fail-closed ARM kernel architecture detection."""
import pathlib
import subprocess
import sys
import tempfile


def run(tool: str, path: pathlib.Path, expected: str, status: int = 0) -> None:
    result = subprocess.run([tool, "detect-arch", str(path)], text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert result.returncode == status, (result.returncode, result.stdout, result.stderr)
    assert result.stdout.strip() == expected, (result.stdout, expected)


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


if __name__ == "__main__":
    main()
