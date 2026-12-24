"""Offline contract checks for stable update selection and artifact verification."""

from hashlib import sha256
import importlib.util
import json
import os
from pathlib import Path
import re
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("pages", "packaging/verify-release.py")
pages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pages)


class Publication(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.dist = self.root / "dist"
        self.dist.mkdir()
        self.version = "1.2.3"
        self.tag = "v1.2.3"
        self.run = dict(repository=dict(full_name=pages.REPO), head_repository=dict(full_name=pages.REPO),
                        event="release", conclusion="success", head_sha="abc", head_branch=self.tag,
                        path=".github/workflows/flatpak.yml", id=42, run_attempt=2)
        self.bundle = self.dist / "ferno-pad-1.2.3-x86_64.flatpak"
        self.bundle.write_bytes(b"tested bundle")
        self.checksum = self.dist / (self.bundle.name + ".sha256")
        self.checksum.write_text(f"{sha256(self.bundle.read_bytes()).hexdigest()}  {self.bundle.name}\n")
        self.release = dict(id=7, draft=False, prerelease=False, tag_name=self.tag,
                            assets=[dict(name=p.name, state="uploaded", digest="sha256:" +
                                         sha256(p.read_bytes()).hexdigest()) for p in (self.bundle, self.checksum)])
        self.build = dict(id=88, name="flatpak-x86_64-1", expired=False)
        self.listing = dict(artifacts=[self.build], total_count=1)
        self.records = {"releases/tags/v1.2.3": self.release, "commits/refs/tags/v1.2.3": dict(sha="abc"),
                        "commits/release": dict(sha="abc"), "releases/latest": dict(id=7),
                        "releases?per_page=100": [[self.release]],
                        "actions/runs/42/artifacts?per_page=100": self.listing}
        mock = patch.object(pages.subprocess, "check_output", side_effect=self.response)
        mock.start()
        self.addCleanup(mock.stop)

    def response(self, command):
        self.assertEqual(command[:2], ["gh", "api"])
        prefix = "repos/infernalpotat/ferno-pad/"
        self.assertTrue(command[2].startswith(prefix))
        return json.dumps(self.records[command[2][len(prefix):]])

    def current(self):
        return pages.current(self.run, "abc", self.version)

    def test_publication_and_retry(self):
        (self.root / "event").write_text(json.dumps(dict(workflow_run=self.run)))
        (self.root / "notepad.pro").write_text("VERSION = 1.2.3\n")
        with patch.dict(os.environ, GITHUB_SHA="abc", GITHUB_EVENT_PATH="event", GITHUB_OUTPUT="outputs"):
            before = Path.cwd()
            try:
                os.chdir(self.root)
                pages.main("select")
                pages.main("verify")
                self.release["prerelease"] = True
                pages.main("select")
                with self.assertRaises(ValueError):
                    pages.main("verify")
            finally:
                os.chdir(before)
        self.assertEqual((self.root / "outputs").read_text(), f"artifact=88\nbundle={self.bundle.name}\n")

    def test_source(self):
        for key, value in dict(head_repository=dict(full_name="fork/app"), path="other", event="pull_request",
                               conclusion="failure", head_sha="changed").items():
            with patch.dict(self.run, {key: value}), self.assertRaises(ValueError):
                self.current()
        for tag in ("v1.2.3-beta", "v1.2.3\n", "v1.02.3", "latest"):
            with patch.dict(self.run, head_branch=tag):
                self.assertIsNone(self.current())
        for key in ("draft", "prerelease"):
            with patch.dict(self.release, {key: True}):
                self.assertIsNone(self.current())

    def test_stale(self):
        for key in ("commits/release", "commits/refs/tags/v1.2.3", "releases/latest"):
            with patch.dict(self.records[key], sha="changed", id=8), self.assertRaises(ValueError):
                self.current()
        newer = dict(self.release, tag_name="v1.10.0", prerelease=True)
        self.records["releases?per_page=100"].append([newer])
        self.assertEqual(self.current(), self.release)
        newer["prerelease"] = False
        with self.assertRaises(ValueError):
            self.current()
        self.version = "1.0.0"
        with self.assertRaises(ValueError):
            self.current()

    def test_artifacts(self):
        for change in (dict(expired=True), dict(name="other"), dict(name="flatpak-x86_64-3")):
            with patch.dict(self.build, change), self.assertRaises(ValueError):
                pages.artifact(self.run)
        self.listing["total_count"] = 2
        with self.assertRaises(ValueError):
            pages.artifact(self.run)
        second = dict(self.build)
        self.listing["artifacts"].append(second)
        with self.assertRaises(ValueError):
            pages.artifact(self.run)
        second.update(name="flatpak-x86_64-2", id=99)
        self.assertEqual(pages.artifact(self.run), 99)

    def test_asset_verification(self):
        for asset in self.release["assets"]:
            for change in (dict(digest="invalid"), dict(state="pending"), dict(name="other")):
                with patch.dict(asset, change), self.assertRaises(ValueError):
                    pages.verify_files(self.release, self.dist)
        self.checksum.write_text("incorrect")
        with self.assertRaises(ValueError):
            pages.verify_files(self.release, self.dist)
        (self.dist / "extra").touch()
        with self.assertRaises(ValueError):
            pages.verify_files(self.release, self.dist)

    def test_reject_link_before_reading(self):
        self.checksum.unlink()
        self.checksum.symlink_to(self.dist / "missing")
        with self.assertRaises(ValueError):
            pages.verify_files(self.release, self.dist)

    def test_workflow_boundaries(self):
        workflow = Path(".github/workflows/pages.yml").read_text()
        candidate, rest = workflow.split("\n  sign:\n")
        sign, deploy = rest.split("\n  deploy:\n")
        for text in ("workflow_run.event == 'release'", "workflow_run.conclusion == 'success'",
                     "github.ref == 'refs/heads/release'", "workflow_run.head_sha == github.sha"):
            self.assertIn(text, candidate)
        self.assertNotIn("secrets.", candidate + deploy + Path(".github/workflows/flatpak.yml").read_text())
        self.assertNotIn(": write", candidate + sign)
        self.assertIn("environment: flatpak-signing", sign)
        self.assertIn("digest-mismatch: error", sign)
        self.assertEqual(sign.count("secrets."), 1)
        self.assertIn("name: github-pages", deploy)
        self.assertNotIn("checkout", deploy)
        for action in re.findall(r"uses: (\S+)", workflow):
            self.assertRegex(action, r"^actions/[-a-z]+@[0-9a-f]{40}$")


if __name__ == "__main__":
    unittest.main()
