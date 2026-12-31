CC       = gcc
MPICC    = mpicc
CFLAGS   = -O3 -Wall -Wextra

SRC_DIR  = src
BIN_DIR  = bin
LOG_DIR  = logs
DATA     = matrices.dat
RESULTS  = results.csv
N       ?= 2048

EXECS = $(BIN_DIR)/data_generator $(BIN_DIR)/matrix_mult_serial $(BIN_DIR)/matrix_mult_mpi

.PHONY: all dirs submit test clean

all: dirs $(EXECS)

dirs:
	mkdir -p $(BIN_DIR) $(LOG_DIR)

$(BIN_DIR)/data_generator: $(SRC_DIR)/data_generator.c
	$(CC) $(CFLAGS) -o $@ $<

$(BIN_DIR)/matrix_mult_serial: $(SRC_DIR)/matrix_mult_serial.c
	$(CC) $(CFLAGS) -o $@ $<

$(BIN_DIR)/matrix_mult_mpi: $(SRC_DIR)/matrix_mult_mpi.c
	$(MPICC) $(CFLAGS) -o $@ $<

# Soumission à Slurm (N modifiable : make submit N=1024)
submit: all
	@echo "Mode,Taille,Processus_Threads,Temps_s" > $(RESULTS)
	./$(BIN_DIR)/data_generator $(N)
	sbatch slurm_jobs/submit_serial.sbatch
	sbatch slurm_jobs/submit_mpi.sbatch
	@echo "Jobs soumis à Slurm."

# Test rapide en local, sans Slurm (petite matrice, 4 processus MPI)
test: all
	@echo "Mode,Taille,Processus_Threads,Temps_s" > $(RESULTS)
	./$(BIN_DIR)/data_generator 64
	./$(BIN_DIR)/matrix_mult_serial $(DATA) $(RESULTS)
	mpirun --oversubscribe -np 4 ./$(BIN_DIR)/matrix_mult_mpi $(DATA) $(RESULTS)
	@echo "Les deux checksums doivent être identiques."

# Supprime uniquement ce qui est régénérable ; reference/ n'est jamais touché.
clean:
	rm -rf $(BIN_DIR) $(LOG_DIR) $(DATA) $(RESULTS)
