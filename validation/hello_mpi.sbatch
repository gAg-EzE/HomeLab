#!/bin/bash
#SBATCH --job-name=hello_mpi
#SBATCH --output=hello_mpi_%j.log
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --partition=debug

mpirun --allow-run-as-root ./hello_mpi
