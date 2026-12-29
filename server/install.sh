#!/bin/sh
# install.sh -- puts FujiAcro's server on this host. Run once, as root:
#
#     sudo sh ~tschak/fujiacro/install.sh
#
# It makes /srv/fujiacro (tschak's, like /srv/fujibarrage: a later acrod
# goes in without sudo), installs acrod and acrod.service from this folder,
# opens TCP 9917 in ufw when ufw is on, and enables and starts the service.
# It never restarts a acrod that is already running.
set -e
here=$(cd "$(dirname "$0")" && pwd)
port=9917
if [ "$(id -u)" != 0 ]; then
    echo "run it with sudo: sudo sh $0" >&2
    exit 1
fi
echo "acrod sha256 $(sha256sum "$here/acrod" | cut -c1-16)..."
install -d -o tschak -g users /srv/fujiacro
install -m 755 -o tschak -g users "$here/acrod" /srv/fujiacro/acrod
install -m 644 "$here/acrod.service" /etc/systemd/system/acrod.service
if ufw status | grep -q "^Status: active"; then
    ufw allow "$port"/tcp comment "FujiAcro"
fi
systemctl daemon-reload
systemctl enable --now acrod
sleep 2
systemctl --no-pager --lines 6 status acrod || true
if ss -ltn | grep -q ":$port "; then
    echo "FujiAcro is up on :$port"
else
    echo "acrod is NOT listening on :$port" >&2
    exit 1
fi
