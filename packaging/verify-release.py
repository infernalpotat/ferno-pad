"""Bind a Pages publication to the successful, current stable Flatpak run."""

import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

REPO = "infernalpotat/ferno-pad"
STABLE = re.compile(r"v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")


def api(path, *flags):
    return json.loads(subprocess.check_output(["gh", "api", f"repos/{REPO}/{path}", *flags]))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def current(run, sha, version):
    tag = run["head_branch"]
    require(run["repository"]["full_name"] == run["head_repository"]["full_name"] == REPO
            and run["event"] == "release" and run["conclusion"] == "success"
            and run["path"] == ".github/workflows/flatpak.yml" and run["head_sha"] == sha,
            "Unexpected workflow or revision")
    if not STABLE.fullmatch(tag):
        return None
    release = api(f"releases/tags/{tag}")
    if release["draft"] or release["prerelease"]:
        return None
    require(tag == f"v{version}" == release["tag_name"], "Version mismatch")
    require(api(f"commits/refs/tags/{tag}")["sha"] == sha == api("commits/release")["sha"],
            "Release branch or tag moved")
    require(api("releases/latest")["id"] == release["id"], "Superseded release")
    # A manually selected GitHub "latest" must not roll the channel back.
    number = tuple(map(int, STABLE.fullmatch(tag).groups()))
    for page in api("releases?per_page=100", "--paginate", "--slurp"):
        for item in page:
            match = STABLE.fullmatch(item["tag_name"])
            if match and not item["prerelease"] and not item["draft"]:
                require(tuple(map(int, match.groups())) <= number, "Older stable version")
    return release


def artifact(run):
    listing = api(f"actions/runs/{int(run['id'])}/artifacts?per_page=100")
    require(len(listing["artifacts"]) == listing["total_count"], "Incomplete artifact list")
    # A retry of only the upload job reuses the last build in this run.
    builds = {}
    for item in listing["artifacts"]:
        match = re.fullmatch(r"flatpak-x86_64-([1-9][0-9]*)", item["name"])
        if match and int(match[1]) <= run["run_attempt"]:
            require(int(match[1]) not in builds, "Ambiguous build")
            builds[int(match[1])] = item
    require(builds, "No tested bundle")
    selected = builds[max(builds)]
    require(not selected["expired"], "Build expired")
    return int(selected["id"])


def verify_files(release, directory):
    name = f"ferno-pad-{release['tag_name'][1:]}-x86_64.flatpak"
    bundle = directory / name
    checksum = directory / (name + ".sha256")
    require(set(directory.iterdir()) == {bundle, checksum}, "Unexpected artifact contents")
    for path in (bundle, checksum):
        require(path.is_file() and not path.is_symlink() and path.stat().st_size > 0,
                "Invalid release file")
    for path in (bundle, checksum):
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        matches = [a for a in release["assets"] if a["name"] == path.name]
        require(len(matches) == 1 and matches[0]["state"] == "uploaded"
                and matches[0]["digest"] == "sha256:" + digest, "Published asset mismatch")
        if path == bundle:
            require(checksum.read_bytes() == f"{digest}  {name}\n".encode(), "Bad checksum")
    return name


def main(mode):
    run = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text())["workflow_run"]
    version = re.findall(r"^VERSION = (.+)$", Path("notepad.pro").read_text(), re.M)
    require(len(version) == 1, "Expected one application version")
    release = current(run, os.environ["GITHUB_SHA"], version[0])
    if mode == "select":
        if release is None:
            print("Skipping non-stable release")
            return
        result = f"artifact={artifact(run)}"
    else:
        require(mode == "verify" and release is not None, "No longer eligible")
        result = "bundle=" + verify_files(release, Path("dist"))
    with Path(os.environ["GITHUB_OUTPUT"]).open("a") as output:
        print(result, file=output)


if __name__ == "__main__":
    main(sys.argv[1])
