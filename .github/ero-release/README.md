# EroClient signed update channel

The owner still signs locally and publishes the GitHub release manually. Do not
put the private key or passphrase in GitHub, Actions, or the owner kit.

1. Upload the Windows ZIP, source ZIP, ZIP.sig, update-manifest.txt,
   latest.json, release-public.pem, SHA256.txt and BUILD-SOURCE.txt to the draft.
2. Publish the release (including numbered alpha/beta prereleases).
3. Check **Actions → EroClient signed update channel**. It verifies the
   published ZIP bytes, byte count and SHA-256, canonical four-line manifest,
   RSA-3072 PKCS#1 v1.5 signature and pinned public-key fingerprint. The owner
   kit latest.json must agree. The source ZIP and other documentation are
   required assets, not covered by the Windows archive's signature.
4. Only then is updates/latest.json advanced; the previous channel stays
   intact if a check fails. Older or equal versions cannot replace it.

The workflow uses the trusted main-branch verifier and the repository-scoped
GITHUB_TOKEN, with contents:write for the sync job. No custom secrets or
client rebuilds are needed. It selects the highest valid-format published tag
numerically, not the most recent publication date. A malformed/unsigned newest
release fails closed rather than silently advertising a different candidate.

The published event covers stable and prerelease releases. A 15-minute
scheduled reconciliation covers release tags pointing at source snapshots
without this workflow, delayed events and missed/concurrent runs. GitHub may
delay schedules, and may disable scheduled workflows after prolonged
repository inactivity. Keep Actions enabled. Manual Run workflow on main is
available: leave tag empty for the newest, and uncheck Verify-only to advance
the channel; Verify-only defaults to enabled. An explicit older tag cannot
roll the channel back. To fix a bad release that has already been advertised,
publish a new, higher version instead of reusing its tag.

The manifest remains the two-asset Alpha.9/10/11 schema. Preserve .github on
main during later source syncs. **Every release target commit must also contain
`.github/workflows/ero-release-sync.yml` copied verbatim from trusted main.**
Check the exact draft target SHA before handing the draft to the owner; checking
only main is insufficient. The release event uses the tagged commit's workflow,
and scheduled reconciliation can be delayed. Never retag a published release to
repair a missing workflow. For an already-published release, use Run workflow on
main with Verify-only disabled; verification and monotonic version checks remain
mandatory.

## Local tests (no owner key, no network)
```sh
cd .github/ero-release
python3 -m unittest -v test_sync
```

If exactly one versioned `.zip.sig` is uploaded under the wrong name, the
workflow verifies the pinned RSA signature against the new release's canonical
manifest and checks the actual ZIP before correcting the asset name in place.
It never repairs ambiguous, invalid or missing signatures, never changes the
signature bytes, and does not modify assets in verify-only mode.
