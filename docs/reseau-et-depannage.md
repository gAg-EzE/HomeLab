# Réseau, incidents et résolutions

Ce document consigne les problèmes **réellement rencontrés** pendant la construction du laboratoire, avec les messages exacts et la correction appliquée. C'est la partie la plus utile du dépôt : la plupart des tutoriels HPC ne documentent que l'état final.

---

## Incident 1 — Aucun bail DHCP dans la VM Proxmox (identification VLAN)

**Symptôme.** La VM invitée `ProxMox VE` ne parvenait pas à obtenir d'adresse sur la carte reliée au `Default Switch` de Hyper-V, donc pas d'accès Internet.

**Cause.** Dans les paramètres de la carte réseau de la VM, l'option **« Activer l'identification LAN virtuelle »** était cochée avec **ID du réseau local virtuel = 2**. Hyper-V étiquetait donc les trames avec le VLAN 2, que le `Default Switch` ne présentait pas en sortie — les requêtes DHCP n'aboutissaient jamais.

**Correction.** Décocher l'identification LAN virtuelle sur la carte concernée (la gestion de bande passante restant désactivée).


> À retenir : un VLAN activé par défaut sur un commutateur virtuel qui ne le gère pas produit exactement le comportement d'un câble débranché. Vérifier la couche 2 avant de suspecter Proxmox.

---

## Incident 2 — Route par défaut fantôme

**Symptôme.** L'ajout d'une route par défaut échouait :

```text
ip route add default ... → "File exists"
```

**Cause.** Une route par défaut résiduelle pointait vers une passerelle inexistante, héritée d'une configuration précédente de la VM.

**Correction.** Supprimer explicitement la route fautive avant d'ajouter la bonne :

```bash
ip route del default
ip route add default via <passerelle_correcte>
```

**Vérification.**

```bash
ip route
ping -c 3 8.8.8.8     # 3 packets transmitted, 3 received, 0% packet loss
```

---

## Incident 3 — Nœuds en état `unk*` : `Invalid credential` alors que la clé est identique

C'est l'incident le plus instructif du projet.

### Symptômes

`sinfo` renvoyait les nœuds en état inconnu :

```text
PARTITION AVAIL  TIMELIMIT  NODES  STATE NODELIST
debug*       up   infinite      4   unk* node[1-4]
```

Journal côté contrôleur `master` :

```text
slurmctld: error: slurm_unpack_received_msg: [[node3]:63205] Protocol authentication error
slurmctld: error: Munge decode failed: Invalid credential
slurmctld: auth/munge: _print_cred: ENCODED: Thu Jan 01 01:00:00 1970
slurmctld: error: auth_g_verify: MESSAGE_NODE_REGISTRATION_STATUS has authentication error: Unspecified error
```

Journal côté nœud `node1` :

```text
node1 slurmd[3223]: error: Munge decode failed: Invalid credential
node1 slurmd[3223]: auth/munge: _print_cred: ENCODED: Thu Jan 01 01:00:00 1970
node1 slurmd[3223]: error: service_connection: slurm_receive_msg: Protocol authentication error
```

Test inter-machines en échec :

```bash
root@master:~# ssh root@node1 "munge -n" | ssh root@master unmunge
unmunge: Error: Invalid credential
```

### Diagnostic

1. Empreinte de la clé sur les cinq machines :

```bash
root@master:~# for h in master node1 node2 node3 node4; do \
  ssh root@$h "md5sum /etc/munge/munge.key"; done
```

Toutes les empreintes étaient **identiques** (`a1affeb64fdc1a9a487e9fe251602876`).

2. Les horloges n'étaient pas en cause : `chrony` était déjà installé et actif sur les cinq machines avant l'installation de MUNGE (écarts de 1 seconde au plus). Le `Thu Jan 01 … 1970` des journaux est ce que Slurm affiche pour un justificatif que MUNGE n'a pas pu décoder (horodatage nul) ; ce n'est pas une preuve de dérive d'horloge.

3. **Cause la plus probable.** Sur Debian, `apt install munge` démarre aussitôt le démon avec une clé générée localement. La clé de `master` a ensuite été copiée par `scp` sur les nœuds, puis `systemctl enable --now munge` n'a pas relancé un démon déjà actif : le *fichier* était le bon (d'où l'empreinte identique), mais le *démon* continuait à utiliser en mémoire son ancienne clé. Le redémarrage de `munge` a effectivement résolu le problème.

### Correction appliquée

Redémarrage complet, dans le bon ordre — MUNGE avant `slurmd`, pour que chaque démon relise la clé :

```bash
root@master:~# systemctl restart munge
root@master:~# for h in node1 node2 node3 node4; do \
  ssh root@$h "systemctl restart munge && sleep 2 && systemctl restart slurmd"; done

root@master:~# systemctl restart slurmctld && sleep 10 && sinfo
PARTITION AVAIL  TIMELIMIT  NODES  STATE NODELIST
debug*       up   infinite      4  idle node[1-4]
```

> **À retenir :** `md5sum` prouve le contenu du *fichier* de clé, pas celle que le démon utilise. Après tout remplacement de `munge.key`, il faut `systemctl restart munge`, puis valider **entre machines** (`ssh root@node1 "munge -n" | ssh root@master unmunge`) : le test local `munge -n | unmunge` réussit même avec des clés différentes. `scontrol update … State=RESUME` n'est d'aucune aide ici : il n'est valable que depuis `DOWN` ou `DRAIN`, pas depuis `UNKNOWN`.

---

## Incident 4 — `systemd-ssh-generator: Failed to query local AF_VSOCK CID`

**Symptôme.** Au redémarrage de `sshd` sur un nœud, une boucle d'erreurs :

```text
root@node3:~# systemctl restart sshd
systemd-ssh-generator[XXXX]: Failed to query local AF_VSOCK CID: Cannot assign requested address
systemd-ssh-generator[XXXX]: Failed to query local AF_VSOCK CID: Cannot assign requested address
(...)
^C
```

**Cause.** Le générateur systemd de SSH tente de créer une socket virtuelle (`AF_VSOCK`) pour la fonctionnalité `ssh over VSOCK`. Cette socket n'est pas disponible dans la VM Proxmox ; l'appel échoue en boucle.

**Correction.** Interruption de la commande bloquante, puis correction de la configuration SSH du nœud (le fichier contenait `PasswordAuthentication yes` et `KbdInteractiveAuthentication no`) et redémarrage propre du service.


> À retenir : `ssh over VSOCK` n'a rien à faire dans un nœud de cluster sans socket virtuelle. Cette erreur est bruyante mais sans rapport avec l'incident MUNGE — ne pas se laisser détourner du vrai problème.

---

## Incident 5 — Mauvais nom de binaire dans les scripts Slurm

**Symptôme.** Un job échouait immédiatement :

```text
/var/spool/slurmd/job00002/slurm_script: ligne 9: ./bin/matrix_serial: Aucun fichier ou dossier de ce nom
```

**Cause.** Le script appelait `matrix_serial`, alors que le `Makefile` produit `matrix_mult_serial`.

**Correction.** Alignement des noms sur la cible du `Makefile`, puis recompilation :

```bash
make        # produit bin/data_generator, bin/matrix_mult_serial, bin/matrix_mult_mpi
```

**Journal.** [`serial_2.log`](../mini_project/reference/logs/failed/serial_2.log)

---

## Incident 6 — `mpirun` refuse de démarrer en root

**Symptôme.** Le job MPI ne démarrait pas, Open MPI/PRRTE refusant l'exécution sous l'utilisateur `root` (« prterun has detected an attempt to run as root »).

**Cause.** Protection par défaut d'Open MPI : l'exécution en `root` sur plusieurs nœuds peut être destructrice en cas d'erreur de configuration.

**Correction.** Ajout du drapeau explicite dans le script de soumission :

```bash
mpirun --allow-run-as-root ./bin/matrix_mult_mpi matrices.dat results.csv
```

**Journal.** [`mpi_4.log`](../mini_project/reference/logs/failed/mpi_4.log)

> ⚠️ Ce drapeau est acceptable dans un laboratoire jetable. En production, la bonne réponse est de créer un utilisateur non privilégié dédié aux jobs MPI.

---

## Incident 7 — `nfs-kernel-server` : « Transaction order is cyclic »

**Symptôme.** Sur `master`, le service NFS ne démarrait pas :

```text
Failed to start nfs-kernel-server.service: Transaction order is cyclic
clnt_create: RPC: Program not registered        # showmount -e localhost
```

Le journal (`journalctl -u nfs-kernel-server`) indiquait `Found ordering cycle on shared.mount/start` : systemd avait généré une unité `shared.mount` pour `/shared` qui formait une boucle de dépendances avec `nfs-server.service`.

**Tentatives sans effet.**
- Un *drop-in* `/etc/systemd/system/nfs-server.service.d/override.conf` redéfinissant `After=` : le générateur systemd ajoute son propre drop-in (`/run/systemd/generator/nfs-server.service.d/order-with-mounts.conf`), l'override ne le neutralise pas.
- Suppression de ce fichier généré : il est recréé à chaque `daemon-reload`.

**Correction.** Masquer l'unité de montage automatique, puis démarrer `rpcbind` avant NFS :

```bash
systemctl mask shared.mount
systemctl daemon-reload
systemctl start rpcbind
systemctl start nfs-server
showmount -e localhost        # /shared 192.168.1.0/24
```

`systemctl status nfs-server` affiche ensuite `active (exited)` : c'est normal, le service est de type *oneshot* (il lance les démons NFS puis se termine).

---

## Bonnes pratiques issues de ces incidents

1. **Vérifier la couche réseau avant l'ordonnanceur** : VLAN et routes d'abord, Slurm ensuite.
2. **Redémarrer `munge` après tout changement de clé** et valider entre machines ; un `Thu Jan 01 … 1970` dans les journaux signale un justificatif illisible (clé différente en mémoire, ou horloge), pas forcément une horloge fausse.
3. **Redémarrer dans l'ordre** : `munge` → `slurmd` → `slurmctld`, avec des temporisations.
4. **Lire les journaux des deux côtés** : contrôleur (`slurmctld`) *et* nœud (`slurmd`) ; la panne d'authentification apparaît sur les deux.
5. **Faire correspondre les noms de binaires** entre `Makefile` et scripts de soumission.
6. **Ne jamais conclure trop vite** : deux erreurs simultanées (VSOCK et MUNGE) n'ont aucune cause commune.
7. **Un service qui « tourne » n'a pas forcément relu sa configuration** : `enable --now` ne relance pas un démon déjà actif.
