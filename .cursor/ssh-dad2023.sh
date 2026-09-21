#!/usr/bin/env bash
# SSH Dad2023 from a Cursor Cloud Agent (userspace Tailscale SOCKS). Do not print the key.
set -euo pipefail
KEY="${FLEET_COP_SSH_KEY:-/tmp/fleet-cop-ssh}"
if [ ! -f "$KEY" ]; then
  echo "ssh-dad2023: missing $KEY (secret FLEET_COP_SSH_KEY_B64, all repositories)" >&2
  exit 1
fi
exec ssh -i "$KEY" -o StrictHostKeyChecking=accept-new \
  -o ProxyCommand="ncat --proxy 127.0.0.1:1055 --proxy-type socks5 %h %p" \
  kelby@100.124.92.80 "$@"
