# Review ledger, PR 125

Two independent reviews. The first rejected. The second accepted the follow-up.

## Review 1

[Review PR 125 diff](bc-cae06284-b080-5584-beed-8c1fd1b9b9cc). Verdict: reject. Range `deb403d4..1f79853a`. Write-up: the review worktree's `_work/REVIEW.md`.

### Finding 1. Provision dialed 127.0.0.1:8091

Blocking. Reproduced on SERVER-2019: health on loopback returned HTTP 0, health on `100.102.12.105:8091` returned 200, and the provision script printed `returned HTTP 0`.

Settled. `dd80777a` puts `TP_URL` on the JSON request, and that url wins over `-Url`. Red log `red-url.txt` (head `c9f67fc7`). Green log `green-url.txt` (head `dd80777a`): the fake server answered HTTP 400, not HTTP 0.

### Finding 2. The registered artwork command includes --dry-run

Does not block. Reproduced as a skip of the client bundle (`exportWillRun` is false). The same command still leases, renders, and can approve. It is the command the minute workers already used. The live proof is the artwork row leaving `requested`.

### Finding 3. The worker updates artwork and captions and cannot create them

Does not block. The contract and the red tests deny create. Day create inserts the requested postcard and the hero caption. A worker create would not be limited to trips that already asked for artwork. No code change.

## Review 2

[Re-review PR 125 fixes](bc-8fa7929d-7606-52e2-8a04-7a067614b374). Verdict: accept. Range `1f79853a..b66b9787`. Write-up kept beside that checkout.

Finding 1: a run printed `returned HTTP 400`. Restoring the provisioner to `1f79853a` printed `returned HTTP 0`. Restoring the registrar left `req.url` undefined. Both files were put back.

Findings 2 and 3: unchanged, and the reviewer did not treat them as new defects.

Path comparison (`d49a4ac3`): GitHub run 41607772181 failed because `realpathSync` kept `RUNNER~1` and PowerShell `GetFullPath` expanded it. The tests now compare `GetFullPath` of both sides. The reviewer ran `GetFullPath` on `C:\PROGRA~1` and `C:\Program Files` (same directory) and on `C:\PROGRA~2` (a different directory, not equal). Red log `red-path.txt`. Green log `green-path.txt` (head `d49a4ac3`, 22 pass).

## What this does not settle

The watcher task is not registered yet. Migration 024 is not on the server yet. Those happen after the merge, from main. Migration 022 stays off production.
