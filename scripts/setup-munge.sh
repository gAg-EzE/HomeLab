#!/bin/bash
# Installation de MUNGE — à exécuter en root sur chaque machine (master + node1..node4).
#
# La clé /etc/munge/munge.key doit être IDENTIQUE partout. Ordre à respecter :
#   1. master : ./setup-munge.sh               (l'installation du paquet génère la clé)
#   2. nœuds  : ./setup-munge.sh               (1re passe : installe munge)
#   3. master : scp /etc/munge/munge.key root@nodeN:/etc/munge/munge.key   (pour chaque nœud)
#   4. nœuds  : ./setup-munge.sh               (2e passe : droits + redémarrage avec la bonne clé)
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Ce script doit être exécuté en root." >&2
    exit 1
fi

apt update
# chrony : MUNGE rejette les justificatifs dont l'horodatage est hors tolérance,
# les horloges doivent donc être synchronisées (voir docs/reseau-et-depannage.md, incident 3).
apt install -y munge libmunge-dev libmunge2 chrony

chown munge:munge /etc/munge/munge.key
chmod 400 /etc/munge/munge.key

systemctl enable --now chrony
systemctl enable munge
# restart (et non « start ») : le démon peut tourner avec l'ancienne clé générée à l'installation.
systemctl restart munge

echo "Empreinte de la clé (doit être identique sur toutes les machines) :"
md5sum /etc/munge/munge.key

echo "Test MUNGE local :"
munge -n | unmunge
echo "Test inter-machines (depuis un nœud) : munge -n | ssh root@master unmunge"
