# Répertoire partagé `/shared` (NFS)

Les binaires MPI et les fichiers de résultats doivent être visibles depuis les 5 machines : `/shared` est exporté par `master` et monté sur `node1` → `node4`.

## Prérequis

Chaque machine doit résoudre les noms `master` et `node1`…`node4` : ajouter le contenu de [`../configs/hosts.example`](../configs/hosts.example) dans `/etc/hosts`.

## Mise en place

```bash
# Sur master (en root)
./scripts/setup-nfs-server.sh

# Sur node1 … node4 (en root)
./scripts/setup-nfs-client.sh
```

Les deux scripts sont idempotents : les relancer n'ajoute pas de ligne en double dans `/etc/exports` ni dans `/etc/fstab`. Le montage client utilise `_netdev,nofail` pour que le démarrage d'un nœud ne bloque pas si `master` est indisponible.

## Vérification

```bash
# Sur un nœud
findmnt /shared
touch /shared/test_$(hostname) && ls /shared
```

## Test de bout en bout (NFS + Slurm + MPI)

Compiler dans `/shared` le programme [`validation/hello_mpi_nfs.c`](../validation/hello_mpi_nfs.c), qui écrit un fichier par processus, puis soumettre le job :

```bash
# sur master
apt install -y openmpi-bin openmpi-common libopenmpi-dev
cp validation/hello_mpi_nfs.c validation/hello_mpi_nfs.sbatch /shared/
mpicc -o /shared/hello_mpi_nfs /shared/hello_mpi_nfs.c
sbatch /shared/hello_mpi_nfs.sbatch
squeue                                  # PD (en attente) puis R (en cours), puis le job disparaît

cat /shared/slurm_*.out
cat /shared/resultat_rank*.txt          # 4 fichiers, un par nœud
```

Quatre fichiers `resultat_rank0.txt` … `resultat_rank3.txt`, chacun nommant le nœud qui l'a produit, prouvent que le partage, Slurm et MPI fonctionnent ensemble.

## Dépannage

### `nfs-kernel-server` refuse de démarrer : « Transaction order is cyclic »

Observé sur `master` (Debian 13), avec en prime `clnt_create: RPC: Program not registered` au `showmount -e localhost`. Le journal (`journalctl -u nfs-kernel-server`) indique `Found ordering cycle on shared.mount/start` : l'unité `shared.mount`, générée automatiquement par systemd pour `/shared`, forme une boucle de dépendances avec `nfs-server.service`.

Correction qui a fonctionné :

```bash
systemctl mask shared.mount
systemctl daemon-reload
systemctl start rpcbind
systemctl start nfs-server
showmount -e localhost        # doit afficher : /shared 192.168.1.0/24
```

Après cela, `systemctl status nfs-server` affiche `active (exited)` : c'est normal (service *oneshot*).

Deux approches essayées auparavant n'ont **pas** suffi : un *drop-in* `override.conf` redéfinissant `After=`, et la suppression de `/run/systemd/generator/nfs-server.service.d/order-with-mounts.conf` (recréé à chaque `daemon-reload`). Détail dans [`reseau-et-depannage.md`](reseau-et-depannage.md).

### Écriture refusée depuis un nœud en root

Par défaut, NFS convertit `root` en utilisateur anonyme (`root_squash`). L'export du script serveur utilise donc `no_root_squash`, car les jobs Slurm s'exécutent en root sur les nœuds (`SlurmdUser=root`). C'est acceptable sur ce réseau de laboratoire isolé (`192.168.1.0/24`), à éviter ailleurs : la bonne solution à terme est un utilisateur non privilégié dédié aux jobs.
