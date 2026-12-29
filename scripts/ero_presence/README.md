# Ero Presence

BestClient — inspiration for Ero Presence. EroClient uses its own implementation and visual identity.

Only the concept was adopted. No BestClient source, assets or API are used.
Заимствована только концепция. Код и графика созданы самостоятельно.

## Deployment

Disabled in alpha.9. No external host is configured. For a small pilot use a single Linux process, Python 3.10+, 1 vCPU and 256–512 MiB RAM. This is an estimate. At 100 concurrent clients expect about five requests per second. The in-memory registry scans sessions per request. Do not scale across workers or rely on the 10,000-entry safety cap as a throughput guarantee.

1. Run python3 -B -m unittest here. As an unprivileged service user run python3 -B server.py under a process supervisor. Bind only to loopback.
2. Use a TLS reverse proxy. Forward only POST /v1/beat to 127.0.0.1:8787, buffer requests, cap at 512 bytes, enforce timeouts, rate limits per source and global limits. Disable access/body logs and forwarded client identifiers. No redirects. Keep the backend port firewalled.
3. Review consent, privacy policy, server rules and hosting jurisdiction before configuring the HTTPS Endpoint in ero_friends.h. Test two distinct participants, a collision, disablement and an outage on a private server. Rebuild and sign only after review. Participation and nameplate marks default off under Visual.
4. Heartbeats every 20 s contain a random session token, room and selected server address SHA-256 hashes, local slot and a digest of room, slot, name and clan. Hashes are pseudonymous and can be guessed from public rosters. The proxy sees the source IP. Opt-out stops requests, records expire within about 60 s. Restart clears all records.
5. Replies contain global participant sessions, requested room count and unique slot proofs for the current room only. Nonmatching address forms can hide matches. Friends are marked only for an unambiguous match in the connected room. Multiple sessions claiming one slot count once and receive no mark. A hostile client can claim a slot or fabricate sessions. Never grant privileges based on it.

## Развёртывание

В alpha.9 адрес сервиса отсутствует. Запустите один процесс Python за HTTPS-прокси по инструкции выше. Оценка для пилота — 1 vCPU, 256–512 МиБ. Отключите журналы запросов, ограничьте их частоту и размер. Сессии хранятся только в памяти около 60 с. Хеши не гарантируют анонимность. Значок не подтверждает личность или подлинность клиента.
