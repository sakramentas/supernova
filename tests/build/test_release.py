# SPDX-License-Identifier: MIT
"""A release PR can carry several packages, including one previously offered for testing."""

import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from tools.build import release


def package(code, digest):
    return {"version": f"1.0.{code}", "versionCode": code, "sha256": digest * 64}


class ReleaseHistory(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        patch_root = patch.object(release, "ROOT", self.root)
        patch_root.start()
        self.addCleanup(patch_root.stop)
        self.header = self.root / "src/host/version.h"
        self.header.parent.mkdir(parents=True)
        release.git("init", "-q")
        release.git("config", "user.name", "Test")
        release.git("config", "user.email", "test@example.org")
        release.git("config", "commit.gpgSign", "false")

    def commit(self, current, older=(), parents=(), source=None):
        source = source or current
        self.header.write_text(
            f'#define SUPERNOVA_VERSION "{source["version"]}"\n'
            f"#define SUPERNOVA_VERSION_CODE {source['versionCode']}\n"
        )
        app = {"id": "0x000000E3", **current, "versions": older}
        (self.root / "spappstore.json").write_text(json.dumps({"apps": [app]}))
        release.git("add", ".")
        tree = release.git("write-tree").strip()
        args = [arg for commit in parents for arg in ("-p", commit)]
        sha = release.git("commit-tree", tree, *args, "-m", current["version"]).strip()
        release.git("update-ref", "HEAD", sha)
        return sha

    def test_merge_keeps_the_right_source_for_each_package(self):
        initial, fix, preview, combined = [package(i, str(i)) for i in range(4)]
        main = self.commit(initial)
        before_tabs = self.commit(package(1, "b"), parents=[main])
        branch = self.commit(fix, parents=[before_tabs])
        experiment = self.commit(preview, parents=[before_tabs])
        older = [preview, fix, initial]
        integrated = self.commit(combined, older, [branch, experiment])
        merged = self.commit(combined, older, [main, integrated])
        for entry, expected in [
            (initial, main),
            (fix, branch),
            (preview, experiment),
            (combined, merged),
        ]:
            with self.subTest(version=entry["version"]):
                self.assertEqual(release.commit_that_published(entry["version"], entry), expected)

    def test_missing_history_and_wrong_header_cannot_be_tagged(self):
        older, current = package(1, "a"), package(2, "b")
        self.commit(current, [older], source={**current, "versionCode": 3})
        for entry in [older, current]:
            with self.subTest(version=entry["version"]), self.assertRaises(SystemExit):
                release.commit_that_published(entry["version"], entry)
