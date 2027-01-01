#!/bin/bash
# Serveur NFS — à exécuter en root sur le master.
set -euo pipefail

SHARE_DIR="/shared"
NETWORK="192.168.1.0/24"
# no_root_squash : les jobs Slurm s'exécutent en root sur les nœuds (SlurmdUser=root) et
# doivent pouvoir écrire dans /shared. Acceptable sur ce réseau de laboratoire isolé,
# à éviter ailleurs (voir README, section Sécurité).
EXPORT_LINE="$SHARE_DIR  $NETWORK(rw,sync,no_subtree_check,no_root_squash)"

apt update
apt install -y nfs-kernel-server
mkdir -p "$SHARE_DIR"

# Idempotent : n'ajoute la ligne que si elle n'est pas déjà présente.
grep -qxF "$EXPORT_LINE" /etc/exports || echo "$EXPORT_LINE" >> /etc/exports

exportfs -ra
systemctl enable --now nfs-kernel-server
exportfs -v

# Si le démarrage échoue avec "Transaction order is cyclic" (Debian 13) :
# voir docs/setup-nfs.md, section Dépannage (systemctl mask shared.mount).
