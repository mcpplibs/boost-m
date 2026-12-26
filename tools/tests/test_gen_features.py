"""Unit tests for tools/gen_features.py manifest rendering and validation."""

import sys
import tempfile
import tomllib
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import gen_features as gf


class ManifestRenderTest(unittest.TestCase):
    def _make_tree(self, files: dict[str, str | bytes]) -> Path:
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        root = Path(td.name)
        for rel, content in files.items():
            path = root / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            if isinstance(content, bytes):
                path.write_bytes(content)
            else:
                path.write_text(content, encoding="utf-8", newline="\n")
        return root

    def test_literal_and_wildcard_include_order_and_comments(self):
        root = self._make_tree(
            {
                "mcpp/mcpp.toml.in": (
                    "[package]\n"
                    'name = "demo"\n'
                    "\n"
                    "[build]\n"
                    '##@include "mcpp/generated/sources.toml"\n'
                    'defines = ["FOO"]\n'
                    "\n"
                    '##@include "mcpp/features/*.toml"\n'
                ),
                "mcpp/generated/sources.toml": 'sources = ["src/a.cppm"]\n',
                "mcpp/features/zeta.toml": '[features.z]\n  defines = ["Z"]\n',
                "mcpp/features/alpha.toml": '[features.a]\n  defines = ["A"]\n',
                "mcpp/features/ignore.txt": "ignored\n",
            }
        )
        rendered = gf.render_manifest(root)
        expected = (
            gf.GENERATED_BANNER
            + "[package]\n"
            + 'name = "demo"\n'
            + "\n"
            + "[build]\n"
            + "# --- from mcpp/generated/sources.toml ---\n"
            + 'sources = ["src/a.cppm"]\n'
            + 'defines = ["FOO"]\n'
            + "\n"
            + "# --- from mcpp/features/alpha.toml ---\n"
            + "[features.a]\n"
            + '  defines = ["A"]\n'
            + "\n"
            + "# --- from mcpp/features/zeta.toml ---\n"
            + "[features.z]\n"
            + '  defines = ["Z"]\n'
        )
        self.assertEqual(rendered, expected)
        parsed = tomllib.loads(rendered)
        self.assertEqual(parsed["build"]["sources"], ["src/a.cppm"])
        self.assertEqual(list(parsed["features"].keys()), ["a", "z"])

    def test_crlf_normalized_to_lf(self):
        root = self._make_tree(
            {
                "mcpp/mcpp.toml.in": b'[package]\r\nname = "demo"\r\n##@include "mcpp/part.toml"\r\n',
                "mcpp/part.toml": b'[features.a]\r\n  defines = ["A"]\r\n\r\n',
            }
        )
        rendered = gf.render_manifest(root)
        self.assertNotIn("\r", rendered)
        self.assertIn("# --- from mcpp/part.toml ---\n[features.a]\n", rendered)

    def test_rejects_nested_include(self):
        root = self._make_tree(
            {
                "mcpp/mcpp.toml.in": '##@include "mcpp/a.toml"\n',
                "mcpp/a.toml": '##@include "mcpp/b.toml"\n',
                "mcpp/b.toml": "x = 1\n",
            }
        )
        with self.assertRaisesRegex(ValueError, "nested ##@include"):
            gf.render_manifest(root)

    def test_rejects_malformed_directive(self):
        for bad in (
            "##@include mcpp/a.toml\n",
            '##@include ""\n',
            '##@include "mcpp/a.toml" trailing\n',
            '##@include "mcpp/"a.toml"\n',
        ):
            root = self._make_tree({"mcpp/mcpp.toml.in": bad})
            with self.assertRaisesRegex(ValueError, "malformed include"):
                gf.render_manifest(root)

    def test_rejects_invalid_patterns(self):
        for pattern in (
            "../secret.toml",
            "/etc/passwd",
            "mcpp\\a.toml",
            "mcpp/**/a.toml",
            "mcpp/*/a.toml",
            "mcpp//a.toml",
            "mcpp/./a.toml",
        ):
            root = self._make_tree({"mcpp/mcpp.toml.in": f'##@include "{pattern}"\n'})
            with self.assertRaises(ValueError, msg=pattern):
                gf.render_manifest(root)

    def test_rejects_missing_file_and_empty_glob(self):
        root = self._make_tree(
            {
                "mcpp/mcpp.toml.in": '##@include "mcpp/missing.toml"\n',
            }
        )
        with self.assertRaisesRegex(ValueError, "not found"):
            gf.render_manifest(root)

        root2 = self._make_tree(
            {
                "mcpp/mcpp.toml.in": '##@include "mcpp/features/*.toml"\n',
                "mcpp/features/readme.txt": "no toml here\n",
            }
        )
        with self.assertRaisesRegex(ValueError, "matched no files"):
            gf.render_manifest(root2)

    def test_load_backend_owned_derives_sources_from_toml(self):
        root = self._make_tree(
            {
                "mcpp/features/log.toml": (
                    "[features.backend-log-simd]\n"
                    '  sources = ["a.cpp", "b.cpp"]\n'
                    "[feature-mutex-groups.log.dump]\n"
                    '  members = ["backend-log-simd"]\n'
                ),
            }
        )
        owned = gf.load_backend_owned(root / "mcpp" / "features")
        self.assertEqual(owned, {"log": {"a.cpp", "b.cpp"}})

    def test_validate_rendered_manifest_checks_mutex_references(self):
        with self.assertRaisesRegex(ValueError, "unknown member"):
            gf.validate_rendered_manifest(
                "[features.asio]\n"
                "[feature-mutex-groups.asio.backend]\n"
                '  members = ["backend-asio-missing"]\n'
            )
        with self.assertRaisesRegex(ValueError, "not in members"):
            gf.validate_rendered_manifest(
                "[features.asio]\n"
                "[features.backend-asio-a]\n"
                "[feature-mutex-groups.asio.backend]\n"
                '  members = ["backend-asio-a"]\n'
                '  default = "backend-asio-b"\n'
            )

    def test_repo_committed_manifest_and_backend_owned(self):
        owned = gf.load_backend_owned()
        self.assertEqual(
            owned.get("log"),
            {
                "upstream/boost/libs/log/src/dump_avx2.cpp",
                "upstream/boost/libs/log/src/dump_ssse3.cpp",
            },
        )
        self.assertTrue(gf.check_committed())
        self.assertTrue(gf.check_committed(render_only=True))


if __name__ == "__main__":
    unittest.main()
