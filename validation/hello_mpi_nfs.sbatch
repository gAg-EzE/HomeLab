#!/bin/bash
#SBATCH --job-name=hello_mpi_nfs
#SBATCH --nodes=4
#SBATCH --ntasks=4
#SBATCH --ntasks-per-node=1
#SBATCH --partition=debug
#SBATCH --output=/shared/slurm_%j.out
#SBATCH --error=/shared/slurm_%j.err
#SBATCH --time=00:05:00

echo "Job $SLURM_JOB_ID démarré sur $(hostname) à $(date)"
echo "Nœuds alloués : $SLURM_JOB_NODELIST"

# --allow-run-as-root : les jobs s'exécutent en root (voir incident 6)
mpirun --allow-run-as-root -np 4 /shared/hello_mpi_nfs

echo "Job terminé à $(date)"
