# Security / Безопасность

11.6.0-alpha.8 is a test candidate. There is no supported stable security branch. Report vulnerabilities to the owner through [private vulnerability reporting](https://github.com/amx655/EroClient-Public/security/advisories/new) if enabled. If unavailable, request a private contact from the maintainer without posting exploit details. Redact account data, tokens, addresses and chat. Include the version, OS and minimal reproduction.

Это тестовая версия. Не публикуйте секреты, журналы чата и детали уязвимости в Issues. Используйте [приватный канал](https://github.com/amx655/EroClient-Public/security/advisories/new), если он доступен, или запросите у владельца защищённый способ связи.

## Verify a release / Проверка сборки

Obtain the owner's public RSA key fingerprint through a trusted independent channel. Verify the fingerprint, manifest signature and the digest for the exact ZIP before extraction. A checksum by itself cannot authenticate the publisher. Never run an unsigned candidate as a trusted update.

Сверьте отпечаток ключа с владельцем по независимому каналу. Проверьте подпись манифеста и сравните последнюю строку манифеста с SHA-256 архива. При несовпадении или отсутствии подписи не устанавливайте обновление.

```powershell
openssl pkey -pubin -in release-public.pem -outform DER -out release-public.der
Get-FileHash .\release-public.der -Algorithm SHA256
openssl dgst -sha256 -verify release-public.pem -signature EroClient-11.6.0-alpha.8-windows-x64.zip.sig update-manifest.txt
Get-Content .\update-manifest.txt
Get-FileHash .\EroClient-11.6.0-alpha.8-windows-x64.zip -Algorithm SHA256
```

The signature covers the exact four-line manifest. See [Seamless Update](scripts/ero_updater/README.md). The public key must be pinned at build time. The owner RSA-3072 public key has SHA-256 fingerprint (DER) `ccc4e1a006088749138bbcac987beb7ec852ca361e54657ebd67b86016be60ca`. Numbered alpha and beta releases require the same signature as final releases. An equal version cannot replace an installed build.

Ключ закрепляется при сборке. Без действительной подписи установка запрещена. Предварительные версии автоматически не доставляются.
