"""Tests for shared dev-dependency directory resolution and sysroot lookup."""

import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

import boost_common as bc
import fetch_mingw_sysroot as fms


def _make_fake_sysroot(base: Path, name: str = "mingw64") -> Path:
    root = base / name
    win_h = root / fms.TARGET / "include" / "windows.h"
    win_h.parent.mkdir(parents=True, exist_ok=True)
    win_h.write_text("", encoding="utf-8")
    (root / "include").mkdir(parents=True, exist_ok=True)
    return root


class DevDepsDirTests(unittest.TestCase):
    def test_unset_and_blank_env_fall_back_to_default(self):
        self.assertEqual(bc.dev_deps_dir(env={}), bc.DEFAULT_DEV_DEPS_DIR)
        self.assertEqual(
            bc.dev_deps_dir(env={bc.DEV_DEPS_DIR_ENV: "   "}),
            bc.DEFAULT_DEV_DEPS_DIR,
        )
        self.assertEqual(
            bc.dev_deps_dir("_archives", "item.7z", env={}),
            bc.DEFAULT_DEV_DEPS_DIR / "_archives" / "item.7z",
        )

    def test_custom_env_absolute_relative_and_tilde(self):
        with tempfile.TemporaryDirectory() as tmp:
            abs_dir = Path(tmp) / "shared"
            self.assertEqual(
                bc.dev_deps_dir(env={bc.DEV_DEPS_DIR_ENV: str(abs_dir)}),
                abs_dir.resolve(),
            )
            self.assertEqual(
                bc.dev_deps_dir("_archives", env={bc.DEV_DEPS_DIR_ENV: str(abs_dir)}),
                abs_dir.resolve() / "_archives",
            )

            rel_path = "relative-deps-dir"
            self.assertEqual(
                bc.dev_deps_dir(env={bc.DEV_DEPS_DIR_ENV: rel_path}),
                Path(rel_path).resolve(),
            )

            self.assertEqual(
                bc.dev_deps_dir(env={bc.DEV_DEPS_DIR_ENV: "~/boost-m-deps"}),
                Path("~/boost-m-deps").expanduser().resolve(),
            )


class SysrootResolutionTests(unittest.TestCase):
    def test_write_marker_is_base_relative_and_portable(self):
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "shared-a"
            dst = Path(tmp) / "shared-b"
            root = _make_fake_sysroot(src, "mingw64")

            fms.write_marker(root, "7z", "deadbeef", base=src)
            marker = json.loads(
                (src / "mingw-sysroot.json").read_text(encoding="utf-8")
            )
            self.assertEqual(marker["root"], "mingw64")

            shutil.move(str(src), str(dst))
            expected = (dst / "mingw64").resolve()
            self.assertEqual(fms.current_root(dst), expected)
            self.assertEqual(bc._bundled_sysroot(dst), expected)

    def test_legacy_marker_only_resolves_against_repo_root_for_default_dir(self):
        with tempfile.TemporaryDirectory() as tmp:
            fake_root = Path(tmp) / "repo"
            default_dir = fake_root / "tools" / "_deps"
            default_sysroot = _make_fake_sysroot(default_dir, "mingw64")
            (default_dir / "mingw-sysroot.json").write_text(
                json.dumps({"root": "tools/_deps/mingw64"}) + "\n", encoding="utf-8"
            )

            other_dir = Path(tmp) / "other"
            other_dir.mkdir()
            (other_dir / "mingw-sysroot.json").write_text(
                json.dumps({"root": "tools/_deps/mingw64"}) + "\n", encoding="utf-8"
            )

            with (
                mock.patch.object(bc, "ROOT", fake_root),
                mock.patch.object(bc, "DEFAULT_DEV_DEPS_DIR", default_dir),
            ):
                self.assertEqual(
                    fms.current_root(default_dir), default_sysroot.resolve()
                )
                self.assertEqual(
                    bc._bundled_sysroot(default_dir), default_sysroot.resolve()
                )
                # Must not leak the worktree's own tools/_deps when another base is used.
                self.assertIsNone(fms.current_root(other_dir))
                self.assertIsNone(bc._bundled_sysroot(other_dir))

    def test_nonexistent_dir_returns_none_without_creating_it(self):
        with tempfile.TemporaryDirectory() as tmp:
            missing = Path(tmp) / "does-not-exist"
            self.assertIsNone(fms.current_root(missing))
            self.assertIsNone(bc._bundled_sysroot(missing))
            self.assertFalse(missing.exists())

    def test_fetch_archive_reuses_verified_archive_in_custom_dir(self):
        with tempfile.TemporaryDirectory() as tmp:
            shared = Path(tmp) / "shared"
            filename = "test-archive.7z"
            payload = b"hello shared archive"
            sha = hashlib.sha256(payload).hexdigest()
            archive = shared / "_archives" / filename
            archive.parent.mkdir(parents=True, exist_ok=True)
            archive.write_bytes(payload)

            with (
                mock.patch.dict(fms.ARCHIVES, {"7z": (filename, sha)}, clear=True),
                mock.patch.object(fms, "_download") as download,
                redirect_stdout(io.StringIO()),
                redirect_stderr(io.StringIO()),
            ):
                got = fms.fetch_archive("7z", force=False, jobs=1, base=shared)

            self.assertEqual(got, archive)
            download.assert_not_called()

    def test_cli_print_path_and_check_respect_env_var(self):
        with tempfile.TemporaryDirectory() as tmp:
            shared = Path(tmp) / "shared"
            missing = Path(tmp) / "missing"

            out = io.StringIO()
            err = io.StringIO()
            with (
                mock.patch.dict(os.environ, {bc.DEV_DEPS_DIR_ENV: str(missing)}),
                mock.patch.object(
                    sys, "argv", ["fetch_mingw_sysroot.py", "--print-path"]
                ),
                redirect_stdout(out),
                redirect_stderr(err),
            ):
                self.assertEqual(fms.main(), 1)
            self.assertIn(str(missing.resolve()), err.getvalue())
            self.assertFalse(missing.exists())

            sysroot = _make_fake_sysroot(shared, "mingw64").resolve()
            fms.write_marker(sysroot, "7z", "deadbeef", base=shared)

            out = io.StringIO()
            with (
                mock.patch.dict(os.environ, {bc.DEV_DEPS_DIR_ENV: str(shared)}),
                mock.patch.object(
                    sys, "argv", ["fetch_mingw_sysroot.py", "--print-path"]
                ),
                redirect_stdout(out),
            ):
                self.assertEqual(fms.main(), 0)
            self.assertEqual(out.getvalue().strip(), str(sysroot))

            out = io.StringIO()
            with (
                mock.patch.dict(os.environ, {bc.DEV_DEPS_DIR_ENV: str(shared)}),
                mock.patch.object(
                    sys, "argv", ["fetch_mingw_sysroot.py", "--check", "--no-probe"]
                ),
                redirect_stdout(out),
            ):
                self.assertEqual(fms.main(), 0)
            self.assertIn(str(sysroot), out.getvalue())

    def test_boost_common_import_uses_env_and_honors_explicit_sysroot(self):
        code = (
            "import json, boost_common as bc; "
            "print(json.dumps({'sysroot': bc.GEN_SYSROOT, 'args': bc.TARGET_ARGS}))"
        )
        with tempfile.TemporaryDirectory() as tmp:
            shared = Path(tmp) / "shared"
            sysroot = _make_fake_sysroot(shared, "mingw64").resolve()
            fms.write_marker(sysroot, "7z", "deadbeef", base=shared)

            env = os.environ.copy()
            env.pop("BOOST_MODULE_GEN_SYSROOT", None)
            env.pop("BOOST_MODULE_GEN_TARGET", None)
            env[bc.DEV_DEPS_DIR_ENV] = str(shared)
            r = subprocess.run(
                [sys.executable, "-c", code],
                cwd=str(bc.TOOLS),
                env=env,
                capture_output=True,
                text=True,
                check=True,
            )
            data = json.loads(r.stdout)
            self.assertEqual(data["sysroot"], str(sysroot))
            self.assertIn(f"--sysroot={sysroot}", data["args"])

            override = str((Path(tmp) / "override").resolve())
            env["BOOST_MODULE_GEN_SYSROOT"] = override
            r2 = subprocess.run(
                [sys.executable, "-c", code],
                cwd=str(bc.TOOLS),
                env=env,
                capture_output=True,
                text=True,
                check=True,
            )
            data2 = json.loads(r2.stdout)
            self.assertEqual(data2["sysroot"], override)
            self.assertIn(f"--sysroot={override}", data2["args"])


if __name__ == "__main__":
    unittest.main()
