#!/bin/sh
set -eu
cd "$(dirname "$0")"
dest=/srv/retro-apps-mall
unit=/etc/systemd/system/retro-apps-mall.service
if [ "$(id -u)" -ne 0 ]; then
    echo "Run on the R210 with: sudo sh install.sh" >&2
    exit 1
fi
if [ -e "$dest" ] || [ -L "$dest" ] || [ -e "$unit" ] || [ -L "$unit" ]; then
    echo "An existing Retro Apps Mall install was found; nothing changed." >&2
    exit 1
fi
if ! ip -4 -o addr show dev br-retro | grep -Fq ' 192.168.77.1/24 '; then
    echo "Expected br-retro at 192.168.77.1/24. No changes made." >&2
    exit 1
fi
if [ -n "$(ss -H -ltn 'sport = :8080')" ]; then
    echo "Port 8080 is already in use. No changes made." >&2
    exit 1
fi
python3 mall.py --verify
install -d -m 755 "$dest/site/downloads"
install -m 644 mall.py "$dest/mall.py"
install -m 644 site/catalog.json "$dest/site/catalog.json"
for file in site/downloads/*; do
    [ -f "$file" ] || continue
    [ ! -L "$file" ] || continue
    install -m 644 "$file" "$dest/site/downloads/"
done
install -m 644 retro-apps-mall.service "$unit"
systemctl daemon-reload
systemctl enable --now retro-apps-mall.service
if ! python3 - <<'PY'
import time
from urllib.request import urlopen
for attempt in range(20):
    try:
        with urlopen("http://192.168.77.1:8080/catalog.xml", timeout=1) as response:
            if b"<catalog" in response.read():
                break
    except OSError:
        time.sleep(0.25)
else:
    raise SystemExit("The local HTTP check failed; inspect journalctl -u retro-apps-mall.")
PY
then
    systemctl disable --now retro-apps-mall.service
    exit 1
fi
printf '%s\n' "Ready on the R210: http://192.168.77.1:8080/"
