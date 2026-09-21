#!/usr/bin/env bash
# SSH Dad2023 from a Cursor Cloud Agent (userspace Tailscale SOCKS). Do not print the key.
set -euo pipefail
KEY=/tmp/fleet-cop-ssh
if [ ! -s "$KEY" ] && [ -n "${FLEET_COP_SSH_KEY_B64:-}" ]; then
  printenv FLEET_COP_SSH_KEY_B64 | tr -d ' \r\n' | base64 -d > "$KEY"
  chmod 600 "$KEY"
fi
if [ ! -s "$KEY" ]; then
  echo "ssh-dad2023: FLEET_COP_SSH_KEY_B64 is empty in this VM. Secret name is FLEET_COP_SSH_KEY_B64, all repositories. Start a new agent after saving it." >&2
  exit 1
fi
if ! head -n 1 "$KEY" | grep -q "OPENSSH PRIVATE KEY"; then
  echo "ssh-dad2023: FLEET_COP_SSH_KEY_B64 did not decode to an OpenSSH private key" >&2
  exit 1
fi
exec ssh -i "$KEY" -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new \
  -o ProxyCommand="ncat --proxy 127.0.0.1:1055 --proxy-type socks5 %h %p" \
  kelby@100.124.92.80 "$@"
