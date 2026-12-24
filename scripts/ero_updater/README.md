# Seamless Update · Windows x64

The Windows helper checks https://raw.githubusercontent.com/amx655/EroClient-Public/updates/latest.json in the background. It accepts one release in the Alpha.9 format and downloads only from fixed GitHub Releases paths. No REST API is required. Only newer signed versions qualify. The optional alternate HTTPS origin is unset pending validation.

Run build.cmd using Go 1.24 or later on Windows x64. For cross compilation run GO111MODULE=off CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -ldflags="-s -w -H=windowsgui" -o EroUpdater.exe . in this directory. Place the binary beside EroClient.exe. No .NET, browser, service or Go runtime installation is required on the player's machine.

## Trust

The owner RSA-3072 public key is pinned in release.go. No private key belongs in the client or repository. Verify its DER fingerprint against SECURITY.md before signing. Test on Windows before public distribution.

Keep the existing detached signature convention. Attach the ZIP and its binary .zip.sig to the same release. Sign the following ASCII sequence with RSA PKCS#1 v1.5 and SHA-256, LF after every line including the last. Substitute the actual version and lowercase ZIP digest. The ZIP digest must also match the GitHub release asset digest.

    amx655/EroClient-Public
    v11.6.0
    EroClient-11.6.0-windows-x64.zip
    <hash>

ZIP limit 256 MiB, extracted limit 1 GiB and 12000 regular files, one root, no explicit directory entries. Include EroClient.exe, EroUpdater.exe and bundled.sha256 (lowercase hashes, two spaces, relative paths with forward slashes). Install in a dedicated writable directory.

## Recovery

With a trusted key, one click downloads and verifies the update. The helper waits for the offline main menu and a normal client exit. Existing CFG files and locally modified or untracked data resources are kept. Unrelated files and the user settings directory are not migrated. Replaced files move to a sibling .ero-update-*/previous directory. If file replacement or process creation fails the helper attempts to restore them in reverse order and launch the previous executable. After interruption, close the game and restore previous over the installation manually. This does not detect crashes after a successful process launch. Keep backups until native verification.

## Owner signing procedure

Keep the matching private key on an offline owner-controlled machine outside Git and staging. Do not generate a different key for a build that already has a pin. Use Python 3.11+ and OpenSSL 3 from the exact source revision.

```sh
python3 scripts/ero_updater/manifest.py /staging/EroClient-11.6.0-alpha.2-windows-x64.zip --sign /offline/owner.key
```

Ship the verified ZIP, update-manifest.txt, ZIP.sig, release-public.pem, SHA256.txt and matching sources. Never upload the private key. Without --sign the script creates only a candidate manifest. The helper reconstructs the same bytes from the release tag, name and hash. Older helpers that only check final releases need a manual upgrade for previews.

## Check diagnostics

On Windows open Settings → EroClient and return to a folder list to check again. Download and installation still require the main menu. Ship the client and helper together. An older client cannot display the new status codes.

The helper retries interrupted signature requests after 1 and 4 seconds. It never retries a partially written ZIP. On GitHub throttling, wait until the displayed cooldown expires and check again. The cooldown survives a restart. No credentials are required.

Read %LOCALAPPDATA%\EroClient\updater.log for check outcomes and launch failures. The helper restarts the log at 64 KiB. CURRENT means no newer release, NETWORK means a request failed, LIMIT includes the next permitted Unix time, DENIED indicates access refusal, METADATA means unusable release data, and SIGNATURE means a missing or invalid signature. START_FAILED win32=2 usually means EroUpdater.exe is missing. Do not disable signature checks or download a standalone helper from an untrusted source.

## Alpha.11

Automatic checks reuse a successful manifest for less than two minutes. This TTL does not start a polling timer. Automatic revalidation uses a two-minute CDN query bucket and can accept 304 with a matching cached source and ETag. Manual checks use a unique query and no-cache headers, without conditional validators. A successful manual check starts a separate one-minute cooldown. Automatic checks never consume it. A per-user lock serializes helpers and server retry deadlines take precedence over either mode. Cached signatures must still verify. Detailed errors remain in Settings and updater.log.

The primary manifest is https://raw.githubusercontent.com/amx655/EroClient-Public/updates/latest.json . The owner may copy latest.json from the owner kit to that branch only after signing and publishing the corresponding assets. The JSON describes one release. It cannot select external URLs or override the key. The signature is fetched from the fixed GitHub release path. Without a valid signature no offer is made. Existing ZIP names and the four-line signed manifest are unchanged.

DOWNLOAD indicates an archive retrieval or staging failure. MANIFEST and SIGNATURE log entries identify the failing stage. Failed checks back off from 15 seconds to 8 minutes and respect longer server deadlines. The second static origin is optional and requires a verified address.
