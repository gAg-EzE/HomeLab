#!/bin/bash
# Client NFS — à exécuter en root sur chaque nœud de calcul (node1 à node4).
set -euo pipefail

SERVER="master"
SHARE_DIR="/shared"
FSTAB_LINE="$SERVER:$SHARE_DIR  $SHARE_DIR  nfs  defaults,_netdev,nofail  0  0"

# Le nom « master » doit se résoudre (voir configs/hosts.example).
if ! getent hosts "$SERVER" >/dev/null; then
    echo "Le nom '$SERVER' ne se résout pas : ajoutez-le dans /etc/hosts (configs/hosts.example)." >&2
    exit 1
fi

apt update
apt install -y nfs-common openmpi-bin
mkdir -p "$SHARE_DIR"

# Idempotent : n'ajoute la ligne que si elle n'est pas déjà présente.
grep -qxF "$FSTAB_LINE" /etc/fstab || echo "$FSTAB_LINE" >> /etc/fstab
systemctl daemon-reload
mount -a
findmnt "$SHARE_DIR"
