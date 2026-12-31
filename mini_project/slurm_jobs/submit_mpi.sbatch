#!/bin/bash
#SBATCH --job-name=matrix_mult_mpi
#SBATCH --output=logs/mpi_%j.log
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --partition=debug

mpirun --allow-run-as-root ./bin/matrix_mult_mpi matrices.dat results.csv
