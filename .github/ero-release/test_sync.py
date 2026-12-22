import base64
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import subprocess

import sync

# Public Alpha.11 signature from the owner's published release; no private key.
SIGNATURE = "h4WEMAynhmgmG6P/fCHONUgIGVu/Sbaz5YC78gzS3hWjaHMQKv+9sBYFcr5cGVxBaI88o/35eyHcAwjfKyFfWUaXq2TX2PBNOkuZ3Qe46omfDMdvjckqy7QNWuRkswQlNZCH4QQL2Lvc4auOrNtTZ9nVarMpDMYekLWkv/W+M5OfsaxHW2Q3c8U5A9JMvnZNAJuSwcH4qVE/NYHbnKXwe9o8EOswIbLUeesiGfsNi1ROb3c7WAni/qkYbDuMlQkISdejroUstplfVb+Q+Qrr/saArcGZlfVdLn52Q5rJkdD76SV/ctUjpTYFma4QtWaegx6W92BurhiRGBU09/6TsQymWiSM93MgoDi07hxRon8ffbe2VHHccT7XLJQ6bNV3cLbSUIrp0qE8FHl7L/Un+aCz0Wom8/5JIB8zjIIDpxzCwfgumCKH4hXPo8jDu7m/GLaEY6mWD4XvWeIqwdN7NGhd0qEtZGXQUEqeMeEk/NXOqPei/txnwmFJ+UmHsNcC"
HASH = "42041c7a1ef3bf2023136aca43c1e434c3bf5d27e0c3c3a56cf4d5351b7bb539"


def fixture(tag="v11.6.0-alpha.11", digest=HASH):
    z = sync.name(tag)
    return {"tag_name": tag, "draft": False, "prerelease": "-" in tag,
            "assets": [{"name": z, "size": 67896937, "digest": "sha256:" + digest},
                       {"name": z + ".sig", "size": 384}]}


def release_fixture(tag="v11.6.0-alpha.11"):
    r = fixture(tag)
    r.update(id=42, published_at="2026-12-22T18:41:00Z")
    for n in ("update-manifest.txt", "release-public.pem", "latest.json", "SHA256.txt",
              "BUILD-SOURCE.txt", f"EroClient-{tag[1:]}-source.zip"):
        r["assets"].append({"name": n, "size": 10, "digest": "sha256:" + HASH})
    for i, a in enumerate(r["assets"]):
        a.update(id=i+1, state="uploaded")
        a.setdefault("digest", "sha256:" + HASH)
    return r


class SyncTests(unittest.TestCase):
    def test_numeric_order(self):
        values = ["v11.6.0-alpha.9", "v11.6.0-alpha.10", "v11.6.0-alpha.11",
                  "v11.6.0-beta.1", "v11.6.0", "v11.6.1-alpha.1", "v12.0.0"]
        self.assertEqual(sorted(values[::-1], key=sync.version), values)

    def test_invalid_tags(self):
        for tag in ("v11.6.0-alpha.0", "v11.6.0-alpha.01", "11.6.0",
                    "v11.6.0-rc.1", "v11.6.0\n", "v11.06.0"):
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                sync.version(tag)

    def test_channel_compatibility(self):
        self.assertEqual(sync.current_manifest(fixture()), fixture())
        self.assertEqual(sync.current_manifest(fixture("v11.6.0-alpha.9")), fixture("v11.6.0-alpha.9"))

    def test_draft_and_flag(self):
        for field in ("draft", "prerelease"):
            r = fixture()
            r[field] = not r[field]
            with self.assertRaises(ValueError):
                sync.manifest(r)

    def test_wrong_digest_size_missing_signature(self):
        for field, value in (("digest", "sha256:bad"), ("size", 0), ("size", 257 << 20)):
            m = fixture()
            m["assets"][0][field] = value
            with self.assertRaises(ValueError):
                sync.manifest(m)
        m = fixture()
        m["assets"].pop()
        with self.assertRaises(KeyError):
            sync.manifest(m)

    def test_duplicate_assets(self):
        m = fixture()
        m["assets"].append(m["assets"][1])
        with self.assertRaises(ValueError):
            sync.manifest(m)

    def test_missing_owner_asset(self):
        r = release_fixture()
        r["assets"].pop()
        with self.assertRaises(ValueError):
            sync.required_assets(r)

    def test_rollback_and_equal_version(self):
        old, new = fixture("v11.6.0-alpha.10"), fixture()
        self.assertTrue(sync.advance(new, old))
        self.assertFalse(sync.advance(old, new))
        self.assertFalse(sync.advance(new, new))
        changed = copy.deepcopy(new)
        changed["assets"][0]["digest"] = "sha256:" + "0" * 64
        with self.assertRaises(ValueError):
            sync.advance(changed, new)

    def test_real_public_signature(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "sig"
            p.write_bytes(base64.b64decode(SIGNATURE))
            msg = sync.canonical(fixture())
            sync.verify_signature(msg, p)
            for bad in (msg.replace(b"alpha.11", b"alpha.10"), msg.replace(b"\n", b"\r\n"),
                        sync.canonical(fixture(digest="0" * 64))):
                with self.assertRaises(subprocess.CalledProcessError):
                    sync.verify_signature(bad, p)
            p.write_bytes(bytes([0]) * 384)
            with self.assertRaises(subprocess.CalledProcessError):
                sync.verify_signature(msg, p)

    def test_real_signature_wrong_key(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "sig"
            p.write_bytes(base64.b64decode(SIGNATURE))
            wrong = Path(d) / "key.pem"
            # Public key altered without any private signing key.
            wrong.write_text(sync.KEY.read_text().replace("tZXcc", "tYXcc"))
            with self.assertRaises((ValueError, subprocess.CalledProcessError)):
                sync.verify_signature(sync.canonical(fixture()), p, wrong)

    def test_corrupted_download(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "file"
            p.write_bytes(b"abc")
            asset = {"size": 3, "digest": "sha256:" + "0" * 64}
            with self.assertRaises(ValueError):
                sync.check_file(p, asset)
            asset["size"] = 4
            with self.assertRaises(ValueError):
                sync.check_file(p, asset)

    def test_asset_download_count_is_not_identity(self):
        r = release_fixture()
        updated = copy.deepcopy(r)
        updated["assets"][0]["download_count"] = 99
        self.assertEqual(sync.required_assets(r), sync.required_assets(updated))

    def test_no_write_on_failed_verification(self):
        with patch.object(sync, "read_current", return_value=(fixture("v11.6.0-alpha.10"), "old")), \
             patch.object(sync, "get_release", return_value=release_fixture()), \
             patch.object(sync, "verify_release", side_effect=ValueError("bad signature")), \
             patch.object(sync, "api") as api:
            with self.assertRaises(ValueError):
                sync.sync("v11.6.0-alpha.11")
            api.assert_not_called()

    def test_concurrent_newer_release_not_overwritten(self):
        with patch.object(sync, "read_current", side_effect=[
            (fixture("v11.6.0-alpha.10"), "old"),
            (fixture("v11.6.0-alpha.12"), "new")]), \
             patch.object(sync, "get_release", return_value=release_fixture()), \
             patch.object(sync, "verify_release", return_value=fixture()), \
             patch.object(sync, "api") as api:
            sync.sync("v11.6.0-alpha.11")
            api.assert_not_called()

    def test_write_contains_only_verified_manifest_and_compare_sha(self):
        with patch.object(sync, "read_current", return_value=(fixture("v11.6.0-alpha.10"), "old")), \
             patch.object(sync, "get_release", return_value=release_fixture()), \
             patch.object(sync, "verify_release", return_value=fixture()), \
             patch.object(sync, "api") as api:
            sync.sync("v11.6.0-alpha.11")
            path, body = api.call_args.args
            self.assertEqual(path, sync.API + "/contents/latest.json")
            self.assertEqual(body["branch"], "updates")
            self.assertEqual(body["sha"], "old")
            self.assertEqual(json.loads(base64.b64decode(body["content"])), fixture())


    def test_alias_repair_requires_full_verification(self):
        r = release_fixture()
        original = copy.deepcopy(r)
        r["assets"][1]["name"] = sync.name("v11.6.0-alpha.10") + ".sig"
        mapped, alias = sync.signature_alias(r)
        self.assertEqual(mapped, original)
        self.assertNotEqual(alias["name"], original["assets"][1]["name"])
        with patch.object(sync, "verify_release", side_effect=ValueError("bad signature")), \
             patch.object(sync, "api") as api:
            with self.assertRaises(ValueError):
                sync.repair_signature_name(r)
            api.assert_not_called()

    def test_alias_repair_valid_signature(self):
        r = release_fixture()
        old = copy.deepcopy(r)
        old["assets"][1]["name"] = sync.name("v11.6.0-alpha.10") + ".sig"
        with patch.object(sync, "verify_release", return_value=fixture()) as verify, \
             patch.object(sync, "get_release", side_effect=[old, r]), \
             patch.object(sync, "api") as api:
            self.assertEqual(sync.repair_signature_name(old), r)
            verify.assert_called_once()
            api.assert_called_once_with(sync.API + "/releases/assets/2",
                                        {"name": sync.name(r["tag_name"]) + ".sig"}, method="PATCH")

    def test_alias_verify_only_never_mutates(self):
        r = release_fixture()
        r["assets"][1]["name"] = sync.name("v11.6.0-alpha.10") + ".sig"
        with patch.object(sync, "verify_release", return_value=fixture()), \
             patch.object(sync, "api") as api:
            self.assertIsNone(sync.repair_signature_name(r, True))
            api.assert_not_called()

    def test_alias_ambiguous_refused(self):
        r = release_fixture()
        r["assets"][1]["name"] = sync.name("v11.6.0-alpha.10") + ".sig"
        extra = copy.deepcopy(r["assets"][1])
        extra["name"] = sync.name("v11.6.0-alpha.9") + ".sig"
        extra["id"] = 50
        r["assets"].append(extra)
        with self.assertRaises(ValueError):
            sync.signature_alias(r)


if __name__ == "__main__":
    unittest.main()
