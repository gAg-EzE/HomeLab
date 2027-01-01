# Architecture du HomeLab HPC

## 1. Vue d'ensemble

Le laboratoire est une pile de virtualisation **à trois étages**. Chaque étage a une fonction précise :

| Étage | Composant | Rôle |
|---|---|---|
| 1 | Windows 11 sur l'hôte `GAGEZE` + **Hyper-V** | Hyperviseur de type 2 de l'hôte physique |
| 2 | VM **`ProxMox VE`** (8 vCPU, 8192 Mo) | Hyperviseur de type 1 **imbriqué** dans Hyper-V |
| 3 | 5 VM **Debian 13** + 1 VM de test | Nœuds réels du cluster |

L'intérêt pédagogique de cette imbrication est double : elle n'exige aucun serveur physique dédié, et elle oblige à traiter les problèmes réels de virtualisation imbriquée (réseau virtuel, VLAN, sockets virtuels, horloges).

## 2. Hôte physique et Hyper-V

- Machine hôte : **`GAGEZE`** sous Windows 11.
- Hyperviseur : **Hyper-V** (Gestionnaire Hyper-V).
- VM invitée : **`ProxMox VE`**, décrite dans ses notes comme *« Machine virtuelle pour tester Proxmox VE »*, créée le **03/03/2026**, génération 2, configuration 12.0, en cluster : **Non**.

Ressources allouées à la VM invitée :

| Paramètre | Valeur |
|---|---|
| Processeurs virtuels | 8 |
| Mémoire | 8192 Mo |
| Contrôleur de disque | SCSI — `Nouveau disque dur virtuel_C…` |
| Lecteur de DVD | Aucun |
| Microprogramme | Démarrer à partir de Fichier |
| Démarrage sécurisé | **Désactivé** (nécessaire pour une VM Linux imbriquée) |
| Carte réseau 1 | `Default Switch` |
| Carte réseau 2 | `Point-WiFi` |
| Identification LAN virtuelle | **désactivée** sur la carte de production (voir [dépannage](reseau-et-depannage.md)) |
| Gestion de bande passante | désactivée (0 Mbits/s min et max) |


## 3. Proxmox VE (hyperviseur imbriqué)

- Version constatée dans l'interface : **Proxmox Virtual Environment 9.1.1**.
- Nom du nœud Proxmox : **`pve`**.
- Accès web : `https://192.168.1.200:8006` (certificat auto-signé).
- Stockages : `local (pve)`, `local-lvm (pve)`, `localnetwork (pve)`.

### Inventaire des machines virtuelles

| VMID | Nom | État | Rôle |
|---|---|---|---|
| 100 | VM 100 | hors tension | première VM de test |
| 101 | **Master** | en cours d'exécution | contrôleur Slurm |
| 102 | **Node1** | en cours d'exécution | nœud de calcul |
| 103 | **Node2** | en cours d'exécution | nœud de calcul |
| 104 | **Node3** | en cours d'exécution | nœud de calcul |
| 105 | **Node4** | en cours d'exécution | nœud de calcul |

### Système invité

Les nœuds tournent sous **Debian GNU/Linux 13 (trixie)**, noyau **6.12.86-1** (visible dans la console de la VM 101). Le bridge Proxmox `vmbr0` porte le réseau du cluster ; `eth0` ne sert qu'à l'accès Internet de l'hyperviseur.

## 4. Réseau

Deux segments, volontairement séparés :

| Segment | Interface | Adressage | Usage |
|---|---|---|---|
| Réseau de cluster | `nic1` → bridge **`vmbr0`** | `192.168.1.0/24` (statique) | communication inter-nœuds, `slurmctld`/`slurmd`, partage `/shared` |
| Accès Internet | **`eth0`** via `Default Switch` Hyper-V | `172.29.183.246/20` en DHCP | sortie Internet de l'hyperviseur uniquement, **VLAN désactivé** |

Détail de l'hôte Proxmox (extrait réel de `ip a`) :

```text
2: eth0:  <BROADCAST,MULTICAST,UP,LOWER_UP>  state UP
    link/ether 00:15:5d:c9:ae:03            (préfixe Hyper-V)
    inet 172.29.183.246/20 brd 172.29.191.255 scope global dynamic eth0
3: nic1:  <BROADCAST,MULTICAST,UP,LOWER_UP>  master vmbr0  state UP
    link/ether 00:15:5d:c9:ae:01
4: vmbr0: <BROADCAST,MULTICAST,UP,LOWER_UP>  state UP
    inet 192.168.1.200/24 scope global vmbr0
```

Interfaces de VM créées automatiquement par Proxmox (`tap*`, `fwbr*`, `fwpr*`, `fwln*`), confirmant les VM actives : `tap101i0` (Master), `tap102i0` (Node1), etc.


Schéma de la pile :

![Topologie réseau du HomeLab](img/topologie-reseau.png)

### Table des nœuds

| Hôte | VMID | IP | Démon |
|---|---|---|---|
| `master` | 101 | `192.168.1.101` | `slurmctld` |
| `node1` | 102 | `192.168.1.102` | `slurmd` |
| `node2` | 103 | `192.168.1.103` | `slurmd` |
| `node3` | 104 | `192.168.1.104` | `slurmd` |
| `node4` | 105 | `192.168.1.105` | `slurmd` |

Le nom d'hôte de la VM 101 est bien `master` (`root@master:~#`, interface réseau `ens18` en `192.168.1.101/24`, adresse MAC `bc:24:11:2a:88:75`).

## 5. Nomenclature des dossiers du dépôt

```text
HomeLab/
├── README.md                  # présentation générale et prise en main
├── LICENSE                    # MIT
├── .gitignore
├── .env.example               # variables de configuration, sans secret
├── configs/
│   ├── slurm.conf             # configuration Slurm réelle (identique sur les 5 machines)
│   └── hosts.example          # entrées /etc/hosts du cluster
├── scripts/
│   ├── setup-munge.sh         # installation MUNGE (clé commune, chrony)
│   ├── setup-nfs-server.sh    # export /shared depuis le master
│   └── setup-nfs-client.sh    # montage /shared sur les nœuds
├── validation/
│   ├── hello_mpi.c            # test MPI multi-nœuds (affiche rang et nœud)
│   ├── hello_mpi.sbatch
│   ├── hello_mpi_nfs.c        # idem + un fichier résultat par processus dans /shared
│   └── hello_mpi_nfs.sbatch
├── docs/
│   ├── architecture.md        # ce document
│   ├── cluster-slurm.md       # ordonnanceur : configuration et exploitation
│   ├── installation-slurm.md  # déroulé complet de l'installation du cluster
│   ├── setup-nfs.md           # partage /shared
│   ├── reseau-et-depannage.md # réseau, incidents et résolutions
│   └── img/topologie-reseau.png
└── mini_project/              # banc d'essai C / MPI
    ├── Makefile
    ├── src/                   # data_generator.c, matrix_mult_serial.c, matrix_mult_mpi.c
    ├── slurm_jobs/            # submit_serial.sbatch, submit_mpi.sbatch
    └── reference/             # mesures réelles conservées (results.csv, logs/)
```

Les dossiers `mini_project/bin/` et `mini_project/logs/` ne sont **pas versionnés** : les binaires sont reconstruits par `make`. Le fichier `mini_project/matrices.dat` (75 Mo, généré par `data_generator`) n'est pas versionné non plus.
