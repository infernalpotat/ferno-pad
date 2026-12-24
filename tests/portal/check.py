"""Opt-in integration test using only transient exports of synthetic documents."""

import os
import shlex
import subprocess
import tempfile
from contextlib import ExitStack
from pathlib import Path

import dbus


def export(documents, path, cleanup):
    """Create a unique, temporary document and revoke it even after a failed check."""
    descriptor = os.open(path if path.exists() else path.parent, os.O_PATH | os.O_CLOEXEC)
    try:
        handle = dbus.types.UnixFd(descriptor)
        if path.exists():
            identifier = documents.Add(handle, False, False)
        else:
            name = dbus.ByteArray(os.fsencode(path.name) + b"\0")
            identifier = documents.AddNamed(handle, name, False, False)
    finally:
        os.close(descriptor)
    cleanup.callback(documents.Delete, identifier)
    app = "org.example.FernoPadTest"
    documents.GrantPermissions(identifier, app, ["read", "write"])
    return Path(os.environ["XDG_RUNTIME_DIR"]) / "doc/by-app" / app / identifier / path.name


def check():
    root = Path(__file__).resolve().parents[2]
    with tempfile.TemporaryDirectory() as directory, ExitStack() as cleanup:
        folder = Path(directory)
        binary = folder / "check"
        environment = dict(os.environ, HOME=directory, XDG_DATA_HOME=str(folder / "data"),
                           XDG_CONFIG_HOME=str(folder / "config"), XDG_CACHE_HOME=str(folder / "cache"),
                           XDG_STATE_HOME=str(folder / "state"))
        flags = subprocess.check_output(
            ["pkg-config", "--cflags", "--libs", "Qt6Core"], text=True, env=environment
        )
        subprocess.run(
            ["c++", "-std=c++20", "-fPIC", "-Wall", "-Wextra", "-Werror", "-Isrc",
             "tests/portal/save.cpp", "src/storage.cpp", "-o", binary, *shlex.split(flags)],
            cwd=root, env=environment, check=True,
        )
        documents = dbus.Interface(
            dbus.SessionBus().get_object("org.freedesktop.portal.Documents",
                                         "/org/freedesktop/portal/documents"),
            "org.freedesktop.portal.Documents",
        )
        source = folder / "sample.md"
        copy = folder / "new.md"
        source.write_bytes(b"# Test\n")
        protected = folder / "protected.md"
        protected.write_bytes(b"Keep")
        os.setxattr(protected, "user.ferno-test", b"private")
        guarded = export(documents, protected, cleanup)
        original = export(documents, source, cleanup)
        destination = export(documents, copy, cleanup)
        subprocess.run([binary, original, destination, guarded], check=True, timeout=15, env=environment)
        if source.read_bytes() != b"# Second edit\n" or copy.read_bytes() != b"# Copy\n":
            raise RuntimeError("Unexpected contents after portal replacement")
        if protected.read_bytes() != b"Keep" or os.getxattr(protected, "user.ferno-test") != b"private":
            raise RuntimeError("Lost original contents or metadata")
    print("Verified metadata protection, portal replacement, creation, repeated saves and cleanup")


if __name__ == "__main__":
    check()
