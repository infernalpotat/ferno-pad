"""Exercise the workflow's upload step with a disposable, offline GitHub CLI substitute."""

import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import textwrap

# The publisher intentionally has no checkout or access to project scripts.
workflow = Path(".github/workflows/flatpak.yml").read_text()
step = workflow.split("      - name: Attach the bundle", 1)[1].split("        run: |\n", 1)[1]
publisher = textwrap.dedent(step)

fake_gh = """#!/usr/bin/env python3
import hashlib, json, os, sys
from pathlib import Path

args = sys.argv[1:]
if args == ["api", "repos/test/repo/commits/refs/tags/v0.1.0", "--jq", ".sha"]:
    print(os.getenv("COMMIT", "tested"))
elif args == ["api", "repos/test/repo/releases/77"]:
    assets = [{"name": p.name, "state": "uploaded",
               "digest": "sha256:" + hashlib.sha256(p.read_bytes()).hexdigest()}
              for p in Path("remote").iterdir()]
    print(json.dumps({"id": 77, "tag_name": os.getenv("REMOTE_TAG", "v0.1.0"),
                      "draft": False, "immutable": False, "assets": assets}))
else:
    assert args[:3] == ["release", "upload", "v0.1.0"] and len(args) == 4, args
    path = Path(args[3])
    with (Path("remote") / path.name).open("xb") as dest:
        dest.write(path.read_bytes())
"""

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    cli = root / "gh"
    cli.write_text(fake_gh)
    cli.chmod(0o700)
    remote = root / "remote"
    remote.mkdir()
    bundle = root / "ferno-pad-0.1.0-x86_64.flatpak"
    checksum = root / (bundle.name + ".sha256")
    bundle.write_bytes(b"tested")
    checksum.write_text(hashlib.sha256(b"tested").hexdigest() + "  " + bundle.name + "\n")

    def check(success, **overrides):
        env = dict(PATH=directory + os.pathsep + os.defpath, GITHUB_REPOSITORY="test/repo",
                   GH_REPO="test/repo", GITHUB_SHA="tested", RELEASE_ID="77", TAG="v0.1.0")
        env.update(overrides)
        result = subprocess.run(["bash", "-euo", "pipefail", "-c", publisher], cwd=root,
                                env=env, capture_output=True, text=True)
        assert (result.returncode == 0) == success, (result.stdout, result.stderr)

    check(False, TAG="v$(touch BAD)")
    assert not (root / "BAD").exists()
    check(False, REMOTE_TAG="v1.0.0")
    assert not list(remote.iterdir())
    stale = remote / checksum.name
    stale.write_text("different checksum")
    check(False)
    assert not (remote / bundle.name).exists()
    stale.unlink()
    check(False, COMMIT="moved")
    assert not list(remote.iterdir())
    check(True)
    assert all((remote / p.name).read_bytes() == p.read_bytes() for p in (bundle, checksum))
    check(True)
    (remote / checksum.name).unlink()
    check(True)
    assert (remote / checksum.name).read_bytes() == checksum.read_bytes()
    (remote / bundle.name).write_bytes(b"other")
    check(False)
    assert (remote / bundle.name).read_bytes() == b"other"
    for path in remote.iterdir():
        path.unlink()
    bundle.write_bytes(b"tampered")
    check(False)
    assert not list(remote.iterdir())

print("Release upload fixture passed")
