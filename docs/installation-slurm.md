# Installation du cluster — déroulé complet

Séquence réellement exécutée, **depuis `master`** (sauf mention contraire), sur Debian 13. Les boucles `for h in … ; do ssh root@$h …` supposent l'accès SSH root **par clé** de `master` vers les 5 machines, `master` compris.

## 0. Prérequis

### SSH par clé

```bash
ssh-keygen -t ed25519
for h in master node1 node2 node3 node4; do ssh-copy-id root@$h; done
ssh root@node1 hostname        # doit répondre sans mot de passe
```

### Noms d'hôtes

Ajouter [`configs/hosts.example`](../configs/hosts.example) à `/etc/hosts` de `master`, puis le propager :

```bash
cat configs/hosts.example >> /etc/hosts
for h in node1 node2 node3 node4; do scp /etc/hosts root@$h:/etc/hosts; done
```

### Synchronisation des horloges

```bash
apt update && apt install -y chrony && systemctl enable --now chrony
for h in node1 node2 node3 node4; do
  ssh root@$h "apt update && apt install -y chrony && systemctl enable --now chrony"
done
```

## 1. Utilisateur `slurm` (même UID/GID sur les 5 machines)

```bash
for h in master node1 node2 node3 node4; do
  ssh root@$h "groupadd -g 64030 slurm && useradd -m -c 'Slurm workload manager' -d /var/lib/slurm -u 64030 -g slurm -s /bin/bash slurm"
done
```

## 2. MUNGE

```bash
# Installation partout (le paquet démarre le démon et génère une clé locale)
for h in master node1 node2 node3 node4; do
  ssh root@$h "apt install -y munge libmunge-dev libmunge2"
done

# La clé de master devient la clé du cluster : copie sur les 4 nœuds
for h in node1 node2 node3 node4; do
  scp /etc/munge/munge.key root@$h:/etc/munge/munge.key
  ssh root@$h "chown munge:munge /etc/munge/munge.key && chmod 400 /etc/munge/munge.key && systemctl restart munge"
done
systemctl restart munge

# Test INTER-machines (le test local réussit même avec des clés différentes)
for h in node1 node2 node3 node4; do
  ssh root@$h "munge -n" | unmunge | grep STATUS
done
```

⚠️ Le `restart` est indispensable : sans lui, le démon déjà lancé garde l'ancienne clé en mémoire (voir [incident 3](reseau-et-depannage.md)). [`scripts/setup-munge.sh`](../scripts/setup-munge.sh) automatise ces étapes machine par machine.

## 3. Partage NFS

Voir [`setup-nfs.md`](setup-nfs.md) (scripts, correction du cycle systemd, test de bout en bout).

## 4. Slurm

```bash
# Paquets (gros paquet, plusieurs minutes)
for h in master node1 node2 node3 node4; do ssh root@$h "apt install -y slurm-wlm"; done

# Répertoires de travail
for h in master node1 node2 node3 node4; do
  ssh root@$h "mkdir -p /var/spool/slurmd /var/spool/slurmctld && chown slurm:slurm /var/spool/slurmctld"
done

# Configuration : copier configs/slurm.conf vers /etc/slurm/slurm.conf sur master, puis
for h in node1 node2 node3 node4; do scp /etc/slurm/slurm.conf root@$h:/etc/slurm/; done
```

## 5. Démarrage et validation

```bash
systemctl enable --now slurmctld
for h in node1 node2 node3 node4; do ssh root@$h "systemctl enable --now slurmd"; done
sleep 10 && sinfo                      # idle node[1-4]
srun -N4 hostname                      # node1 … node4
```

## Si les nœuds restent en `unk*`

| Vérification | Commande |
|---|---|
| Journal du contrôleur | `journalctl -u slurmctld --no-pager \| tail -30` |
| Journal d'un nœud | `ssh root@node1 "journalctl -u slurmd --no-pager \| tail -20"` |
| MUNGE entre machines | `ssh root@node1 "munge -n" \| ssh root@master unmunge` |
| Clé identique (fichier) | `md5sum /etc/munge/munge.key` sur les 5 machines |
| Détail d'un nœud | `scontrol show node node1` |

Points à connaître :

- `unk*` signifie que `slurmctld` n'a pas encore reçu l'enregistrement du nœud ; avec `Munge decode failed: Invalid credential`, c'est un problème d'authentification, pas de réseau.
- `scontrol update NodeName=… State=RESUME` ne fonctionne que depuis `DOWN` ou `DRAIN` : depuis `UNKNOWN`, il est refusé.
- Après correction de MUNGE, redémarrer **dans l'ordre** : `munge` (partout), `slurmd` (nœuds), `slurmctld` (master), avec quelques secondes entre chaque.
