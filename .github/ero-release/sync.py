#!/usr/bin/env python3
"""Verify owner-signed published assets and advance only updates/latest.json."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

REPO = "amx655/EroClient-Public"
API = "repos/" + REPO
PIN = "ccc4e1a006088749138bbcac987beb7ec852ca361e54657ebd67b86016be60ca"
KEY = Path(__file__).with_name("release-public.pem")
TAG = re.compile(r"v(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})(?:-(alpha|beta)\.([1-9][0-9]{0,5}))?")
DIGEST = re.compile(r"sha256:[0-9a-f]{64}")
MAX_ZIP = 256 << 20


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def version(tag):
    m = TAG.fullmatch(tag) if isinstance(tag, str) else None
    require(m is not None, "Invalid EroClient version tag")
    major, minor, patch, stage, seq = m.groups()
    return (int(major), int(minor), int(patch),
            {"alpha": 0, "beta": 1, None: 2}[stage], int(seq or 0))


def name(tag):
    version(tag)
    return f"EroClient-{tag[1:]}-windows-x64.zip"


def size_valid(n, maximum):
    return type(n) is int and 0 < n <= maximum


def manifest(release):
    tag = release["tag_name"]
    zip_name = name(tag)
    require(release["draft"] is False, "Draft release")
    require(release["prerelease"] is ("-" in tag), "Incorrect prerelease flag")
    assets = release["assets"]
    require(isinstance(assets, list), "Invalid assets")
    entries = {a["name"]: a for a in assets}
    require(len(entries) == len(assets), "Duplicate asset names")
    a = entries[zip_name]
    s = entries[zip_name + ".sig"]
    require(size_valid(a["size"], MAX_ZIP), "Invalid ZIP size")
    require(isinstance(a.get("digest"), str) and DIGEST.fullmatch(a["digest"]),
            "Missing or malformed ZIP digest")
    require(type(s["size"]) is int and s["size"] == 384, "Invalid RSA-3072 signature size")
    return {"tag_name": tag, "draft": False, "prerelease": release["prerelease"],
            "assets": [{"name": zip_name, "size": a["size"], "digest": a["digest"]},
                       {"name": zip_name + ".sig", "size": 384}]}


def current_manifest(obj):
    require(len(obj["assets"]) == 2, "Unexpected current manifest asset count")
    normalized = manifest(obj)
    require(obj == normalized, "Unexpected current manifest format")
    return normalized


def advance(candidate, current):
    # Equal versions are immutable; a repeated run is a no-op, not an overwrite.
    old, new = version(current["tag_name"]), version(candidate["tag_name"])
    if new < old:
        return False
    if new == old:
        require(candidate == current, "Same version has different metadata; publish a new version")
        return False
    return True


def canonical(m):
    a = m["assets"][0]
    return f"{REPO}\n{m['tag_name']}\n{a['name']}\n{a['digest'][7:]}\n".encode("ascii")


def sha256(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def verify_signature(payload, sig_path, key=KEY):
    der = subprocess.check_output(["openssl", "pkey", "-pubin", "-in", str(key), "-outform", "DER"])
    require(hashlib.sha256(der).hexdigest() == PIN, "Public key pin mismatch")
    require(sig_path.stat().st_size == 384, "Invalid signature length")
    subprocess.run(["openssl", "dgst", "-sha256", "-verify", str(key),
                    "-signature", str(sig_path)], input=payload, check=True)


def required_assets(release):
    m = manifest(release)
    require(isinstance(release.get("published_at"), str) and release["published_at"],
            "Release has not been published")
    zip_name = m["assets"][0]["name"]
    source = f"EroClient-{m['tag_name'][1:]}-source.zip"
    required = {zip_name: MAX_ZIP, zip_name + ".sig": 384,
                source: MAX_ZIP, "update-manifest.txt": 4096,
                "latest.json": 16384, "release-public.pem": 4096,
                "SHA256.txt": 16384, "BUILD-SOURCE.txt": 16384}
    entries = {a["name"]: a for a in release["assets"]}
    for n, limit in required.items():
        a = entries.get(n, {})
        require(a.get("state") == "uploaded" and size_valid(a.get("size"), limit),
                f"Missing or invalid published asset: {n}")
        require(isinstance(a.get("digest"), str) and DIGEST.fullmatch(a["digest"]),
                f"Missing or invalid asset digest: {n}")
    return m, {n: {k: entries[n][k] for k in ("id", "name", "size", "digest", "state")}
               for n in required}


def download(tag, asset, directory):
    n = asset["name"]
    # Fixed public release URL; do not pass GH_TOKEN to the download endpoint.
    target = directory / n
    subprocess.run(["curl", "--fail", "--silent", "--show-error", "--location",
                    "--proto", "=https", "--proto-redir", "=https", "--max-redirs", "5",
                    "--retry", "2", "--connect-timeout", "15", "--max-time", "180",
                    "--max-filesize", str(asset["size"]), "--output", str(target),
                    f"https://github.com/{REPO}/releases/download/{tag}/{n}"], check=True)
    check_file(target, asset)
    return target


def check_file(path, asset):
    require(path.stat().st_size == asset["size"], f"Size mismatch: {path.name}")
    require("sha256:" + sha256(path) == asset["digest"], f"SHA-256 mismatch: {path.name}")


def verify_release(release, directory, get=download):
    m, assets = required_assets(release)
    tag = m["tag_name"]
    zip_name = m["assets"][0]["name"]
    # Verify the small signed payload first, then the exact full ZIP.
    files = {}
    for n in (zip_name + ".sig", "update-manifest.txt", "release-public.pem", "latest.json"):
        files[n] = get(tag, assets[n], directory)
        check_file(files[n], assets[n])
    require(files["update-manifest.txt"].read_bytes() == canonical(m), "Noncanonical signed manifest")
    der = subprocess.check_output(["openssl", "pkey", "-pubin", "-in",
                                   str(files["release-public.pem"]), "-outform", "DER"])
    require(hashlib.sha256(der).hexdigest() == PIN, "Published public key differs from trusted pin")
    verify_signature(canonical(m), files[zip_name + ".sig"])
    require(current_manifest(json.loads(files["latest.json"].read_bytes())) == m,
            "Published latest.json differs from verified metadata")
    check_file(get(tag, assets[zip_name], directory), assets[zip_name])
    return m


def signature_alias(release):
    """Normalize a single misnamed versioned signature for verification only."""
    expected = name(release["tag_name"]) + ".sig"
    assets = release["assets"]
    if any(a["name"] == expected for a in assets):
        return release, None
    candidates = [a for a in assets
                  if re.fullmatch(r"EroClient-[0-9A-Za-z.-]+-windows-x64[.]zip[.]sig", a["name"])]
    require(len(candidates) == 1,
            f"Expected {expected}; cannot uniquely identify a misnamed signature")
    alias = candidates[0]
    require(type(alias.get("id")) is int and alias["id"] > 0, "Invalid signature asset ID")
    normalized = {**release, "assets": [
        {**a, "name": expected} if a is alias else a for a in assets]}
    required_assets(normalized)
    return normalized, alias


def repair_signature_name(release, verify_only=False):
    normalized, alias = signature_alias(release)
    if alias is None:
        return release
    tag = release["tag_name"]
    expected = name(tag) + ".sig"

    def get(tag, asset, directory):
        return download(tag, alias if asset["name"] == expected else asset, directory)

    # Authenticate the canonical current-version manifest AND actual ZIP bytes.
    # Never rename a stale/wrong signature just because it has the right size.
    with tempfile.TemporaryDirectory() as tmp:
        verify_release(normalized, Path(tmp), get)
    if verify_only:
        print(f"Verified mislabeled signature {alias['name']}; verify-only, no rename.")
        return None
    fresh = get_release(tag)
    mapped, old = signature_alias(fresh)
    require(fresh["id"] == release["id"] and old is not None and
            old["name"] == alias["name"] and
            required_assets(mapped) == required_assets(normalized),
            "Release changed during signature verification")
    api(API + "/releases/assets/" + str(alias["id"]), {"name": expected}, method="PATCH")
    repaired = get_release(tag)
    require(repaired["id"] == release["id"] and
            required_assets(repaired) == required_assets(normalized),
            "Signature rename did not produce the verified release")
    print(f"Corrected verified signature name: {alias['name']} -> {expected}")
    return repaired


def api(path, payload=None, paginate=False, method="PUT"):
    cmd = ["gh", "api", "-H", "Accept: application/vnd.github+json", path]
    if paginate:
        cmd += ["--paginate", "--slurp"]
    if payload is not None:
        cmd += ["--method", method, "--input", "-"]
    result = subprocess.run(cmd, input=None if payload is None else json.dumps(payload),
                            text=True, stdout=subprocess.PIPE, check=True)
    return json.loads(result.stdout)


def read_current():
    obj = api(API + "/contents/latest.json?ref=updates")
    require(obj["encoding"] == "base64", "Cannot read current manifest")
    return current_manifest(json.loads(base64.b64decode(obj["content"]))), obj["sha"]


def get_release(tag):
    version(tag)
    obj = api(API + "/releases/tags/" + tag)
    require(obj["tag_name"] == tag, "Release tag mismatch")
    return obj


def newest_release():
    pages = api(API + "/releases?per_page=100", paginate=True)
    candidates = [r for page in pages for r in page
                  if r.get("draft") is False and isinstance(r.get("tag_name"), str)
                  and TAG.fullmatch(r["tag_name"])]
    require(candidates, "No published EroClient releases")
    return max(candidates, key=lambda r: version(r["tag_name"]))["tag_name"]


def sync(tag=None, verify_only=False):
    if os.environ.get("GITHUB_REPOSITORY") not in (None, REPO):
        raise ValueError("Wrong repository")
    current, _ = read_current()
    tag = tag or newest_release()
    if version(tag) < version(current["tag_name"]):
        require(not verify_only, "Requested version is older than current manifest")
        print("Older release ignored; current manifest unchanged.")
        return
    release = get_release(tag)
    normalized, alias = signature_alias(release)
    m, _ = required_assets(normalized)
    if alias is not None and not advance(m, current) and not verify_only:
        raise ValueError("Refusing to modify already advertised release")
    if alias is not None:
        release = repair_signature_name(release, verify_only)
        if release is None:
            return
        m, _ = required_assets(release)
    if not advance(m, current) and not verify_only:
        print(f"{tag} already advertised; no change.")
        return
    with tempfile.TemporaryDirectory() as tmp:
        m = verify_release(release, Path(tmp))
    # Detect replacement/unpublication during verification, before touching the channel.
    fresh = get_release(tag)
    require(fresh["id"] == release["id"] and
            required_assets(fresh) == required_assets(release),
            "Release changed during verification")
    print(f"Verified {tag}: RSA-3072, SHA-256 and ZIP size")
    if verify_only:
        print("Verify-only: channel unchanged.")
        return
    # Refresh both version and blob SHA. Contents API uses SHA as optimistic lock;
    # if another writer wins, the request fails rather than overwriting their update.
    current, sha = read_current()
    if not advance(m, current):
        print("Channel already current or newer; no change.")
        return
    data = (json.dumps(m, indent=2) + "\n").encode("ascii")
    api(API + "/contents/latest.json", {
        "message": f"Advertise verified EroClient {tag}", "branch": "updates",
        "sha": sha, "content": base64.b64encode(data).decode("ascii")
    })
    print(f"Updated updates/latest.json to {tag}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--tag", help="Explicit published version; default: highest numeric release")
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    sync(args.tag, args.verify_only)
