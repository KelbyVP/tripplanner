#!/usr/bin/env bash
# Cursor Cloud Agent start hook. Idempotent. Do not print secrets.
# Joins Kelby's tailnet so the Door on Dad2023 is reachable. No Spark SSH.
set -euo pipefail

SOCK=/tmp/tailscale/tailscaled.sock
mkdir -p /tmp/tailscale

if ! command -v tailscale >/dev/null 2>&1; then
  curl -fsSL https://tailscale.com/install.sh | sh
fi

if [ ! -S "$SOCK" ]; then
  tailscaled --tun=userspace-networking \
    --outbound-http-proxy-listen=localhost:1054 \
    --socks5-server=localhost:1055 \
    --state=/tmp/tailscale/tailscaled.state \
    --socket="$SOCK" >/tmp/tailscale/tailscaled.log 2>&1 &
  for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
    [ -S "$SOCK" ] && break
    sleep 0.2
  done
fi

if [ -z "${TAILSCALE_AUTH_KEY:-}" ]; then
  echo "cloud-start: TAILSCALE_AUTH_KEY missing" >&2
  exit 1
fi

tailscale --socket="$SOCK" up \
  --auth-key="$TAILSCALE_AUTH_KEY" \
  --hostname="${TAILSCALE_HOSTNAME:-cursor-cloud}" \
  --accept-routes=false >/dev/null

command -v ncat >/dev/null 2>&1 || {
  sudo apt-get update -qq
  sudo apt-get install -y ncat
}

export HTTP_PROXY=http://127.0.0.1:1054
export HTTPS_PROXY=http://127.0.0.1:1054
export ALL_PROXY=socks5h://127.0.0.1:1055
export FLEET_DOOR="${FLEET_DOOR:-http://100.124.92.80:7701}"

echo "cloud-start: tailnet up door=$FLEET_DOOR"
