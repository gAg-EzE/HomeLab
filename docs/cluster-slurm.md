# Cluster Slurm — configuration et exploitation

## 1. Rôle du cluster

Le cluster sert de **plateforme d'entraînement** : on y apprend à soumettre des jobs, à lire les états des nœuds et à diagnostiquer les pannes d'authentification, sur une infrastructure dont on contrôle tous les étages.

- **Ordonnanceur** : Slurm **24.11.5**
- **Nom du cluster** : `cluster`
- **Topologie** : 1 nœud contrôleur (`master`) + 4 nœuds de calcul (`node1` → `node4`)
- **Authentification** : `auth/munge`
- **Partition** : `debug` (par défaut, `MaxTime=INFINITE`)

## 2. Fichier `/etc/slurm/slurm.conf`

Configuration réelle relevée sur le nœud `master` (copie dans [`../configs/slurm.conf`](../configs/slurm.conf)) :

```ini
ClusterName=cluster
SlurmctldHost=master

AuthType=auth/munge
CryptoType=crypto/munge

SlurmctldPort=6817
SlurmdPort=6818
SlurmdSpoolDir=/var/spool/slurmd
StateSaveLocation=/var/spool/slurmctld
SlurmUser=slurm
SlurmdUser=root

ProctrackType=proctrack/linuxproc
TaskPlugin=task/none

SchedulerType=sched/backfill
SelectType=select/cons_tres
SelectTypeParameters=CR_Core

SlurmctldDebug=info
SlurmdDebug=info

NodeName=node[1-4] CPUs=1 RealMemory=900 State=UNKNOWN
PartitionName=debug Nodes=node[1-4] Default=YES MaxTime=INFINITE State=UP
```

### Points à noter

- `State=UNKNOWN` est l'état **initial** écrit dans le fichier de configuration. Tant que les nœuds n'ont pas enregistré leur statut auprès du contrôleur, `sinfo` affiche `unk*`.
- `SlurmdUser=root` simplifie le laboratoire mais n'est pas la configuration recommandée en production.
- Ressources volontairement minimales : `CPUs=1` et `RealMemory=900` par nœud. Cela suffit pour les jobs du mini-projet (matrices jusqu'à N = 2048) et garde la consommation de l'hôte raisonnable.
- `SchedulerType=sched/backfill` permet de faire passer de petits jobs lorsqu'un job plus long attend des ressources.


## 3. Démarrage / redémarrage du cluster

La séquence utilisée, avec son résultat :

```bash
root@master:~# for h in node1 node2 node3 node4; do \
  ssh root@$h "systemctl restart munge && sleep 5 && systemctl restart slurmd"; done

root@master:~# systemctl restart slurmctld && sleep 15 && sinfo
PARTITION AVAIL  TIMELIMIT  NODES  STATE NODELIST
debug*       up   infinite      4  idle node[1-4]
```

L'ordre compte : **MUNGE d'abord** (service d'authentification), **puis `slurmd`** sur chaque nœud, **enfin `slurmctld`** sur le contrôleur. Après le redémarrage du contrôleur, celui-ci récupère son état (`Recovered state of 4 nodes`).

## 4. Commandes d'exploitation utiles

| Commande | Objet |
|---|---|
| `sinfo` | état des partitions et des nœuds |
| `srun -N4 hostname` | lancer une commande sur 4 nœuds (validation du cluster) |
| `sbatch <fichier>.sbatch` | soumettre un job |
| `squeue` | file des jobs |
| `sacct` | historique des jobs |
| `scontrol show node node1` | détails d'un nœud |
| `journalctl -u slurmctld --no-pager \| tail -40` | journal du contrôleur |
| `journalctl -u slurmd --no-pager \| tail -40` | journal d'un nœud |

Validation finale réellement exécutée sur le nœud `master` :

```bash
root@master:~# srun -N4 hostname
node4
node3
node1
node2
```

Un job distribué sur 4 nœuds renvoie bien les 4 noms d'hôtes : les nœuds sont enregistrés, authentifiés et opérationnels.

## 5. Scripts de soumission du mini-projet

Les deux scripts sont dans [`../mini_project/slurm_jobs/`](../mini_project/slurm_jobs).

### `submit_serial.sbatch`

```bash
#!/bin/bash
#SBATCH --job-name=matrix_mult_serial
#SBATCH --output=logs/serial_%j.log
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --partition=debug

./bin/matrix_mult_serial matrices.dat results.csv
```

### `submit_mpi.sbatch`

```bash
#!/bin/bash
#SBATCH --job-name=matrix_mult_mpi
#SBATCH --output=logs/mpi_%j.log
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --partition=debug

mpirun --allow-run-as-root ./bin/matrix_mult_mpi matrices.dat results.csv
```

`--allow-run-as-root` est indispensable ici : les scripts Slurm s'exécutent en `root` (voir aussi `SlurmdUser=root`), et `mpirun` refuse par défaut de démarrer sous cet utilisateur.

## 6. Journal du contrôleur — observations

Extraits du journal `slurmctld` sur `master` :

```text
slurmctld.service: Referenced but unset environment variable evaluates to an empty string: SLURMCTLD_OPTIONS
error: Configured MailProg is invalid
_read_slurm_cgroup_conf: No cgroup.conf file (/etc/slurm/cgroup.conf), using defaults
sched: _slurm_rpc_allocate_resources JobId=1 NodeList=node[1-4] usec=390
_job_complete: JobId=1 WEXITSTATUS 0
_job_complete: JobId=1 done
error: slurm_send_node_msg: [socket: [19924]] slurm_bufs_sendto(msg_type=SRUN_JOB_COMPLETE) failed: Connection reset by peer
```

Interprétation :

| Message | Gravité | Commentaire |
|---|---|---|
| `SLURMCTLD_OPTIONS` vide | mineure | message systemd, sans effet ici |
| `Configured MailProg is invalid` | mineure | aucun programme de messagerie configuré — attendu |
| `No cgroup.conf file` | mineure | Slurm retombe sur ses valeurs par défaut ; aucune contrainte mémoire par cgroup n'est donc appliquée |
| `Connection reset by peer` sur `SRUN_JOB_COMPLETE` | mineure | le job 1 s'est terminé (`WEXITSTATUS 0`, `done`) juste après la fermeture du socket côté nœud |

Le job **JobID=1** a bien été alloué sur `node[1-4]` et s'est terminé avec un code de sortie 0.

## 7. Ce qu'il reste à améliorer

- Créer `/etc/slurm/cgroup.conf` pour encadrer réellement la mémoire des jobs (utile sur des nœuds annoncés à 900 Mo).
- Configurer `MailProg` ou le supprimer pour faire taire l'avertissement.
- Définir `SLURMCTLD_OPTIONS` pour rendre le service explicite.
- Explorer `sacct` pour collecter des métriques de jobs historiques exploitables dans un tableau de bord.
