#!/bin/bash
#SBATCH --job-name=matrix_mult_serial
#SBATCH --output=logs/serial_%j.log
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --partition=debug

./bin/matrix_mult_serial matrices.dat results.csv
