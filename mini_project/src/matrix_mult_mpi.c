#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>

/* Lit count valeurs dans f ; retourne 0 si OK, -1 sinon. */
static int read_values(FILE *f, double *dst, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (fscanf(f, "%lf", &dst[i]) != 1) return -1;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    const char *input_file = (argc > 1) ? argv[1] : "matrices.dat";
    const char *output_csv = (argc > 2) ? argv[2] : "results.csv";

    int n = 0;
    double *A = NULL, *B = NULL, *C = NULL;

    if (rank == 0) {
        FILE *f = fopen(input_file, "r");
        if (!f) {
            perror("Erreur ouverture du fichier de données");
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        if (fscanf(f, "%d", &n) != 1 || n <= 0) {
            fprintf(stderr, "Erreur : taille N invalide dans %s\n", input_file);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        size_t count = (size_t)n * (size_t)n;
        A = malloc(count * sizeof(double));
        B = malloc(count * sizeof(double));
        C = malloc(count * sizeof(double));
        if (!A || !B || !C) {
            fprintf(stderr, "Erreur : allocation mémoire impossible (N=%d)\n", n);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        if (read_values(f, A, count) != 0 || read_values(f, B, count) != 0) {
            fprintf(stderr, "Erreur : %s est incomplet ou corrompu (attendu %zu valeurs par matrice)\n",
                    input_file, count);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        fclose(f);
    }

    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);

    /* Le découpage par lignes exige que N soit divisible par le nombre de processus. */
    if (n % size != 0) {
        if (rank == 0)
            fprintf(stderr, "Erreur : N=%d n'est pas divisible par %d processus\n", n, size);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    size_t count = (size_t)n * (size_t)n;
    int rows_per_proc = n / size;
    size_t local_count = (size_t)rows_per_proc * (size_t)n;

    double *local_A = malloc(local_count * sizeof(double));
    double *local_C = calloc(local_count, sizeof(double));
    if (rank != 0) B = malloc(count * sizeof(double));
    if (!local_A || !local_C || !B) {
        fprintf(stderr, "Erreur (rang %d) : allocation mémoire impossible\n", rank);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    MPI_Bcast(B, (int)count, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Scatter(A, (int)local_count, MPI_DOUBLE, local_A, (int)local_count, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    MPI_Barrier(MPI_COMM_WORLD);
    double start = MPI_Wtime();

    /* Ordre i-k-j, identique à la version séquentielle */
    for (int i = 0; i < rows_per_proc; i++) {
        for (int k = 0; k < n; k++) {
            double a = local_A[(size_t)i * n + k];
            for (int j = 0; j < n; j++) {
                local_C[(size_t)i * n + j] += a * B[(size_t)k * n + j];
            }
        }
    }

    double elapsed = MPI_Wtime() - start;

    MPI_Gather(local_C, (int)local_count, MPI_DOUBLE, C, (int)local_count, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        double checksum = 0.0;
        for (size_t i = 0; i < count; i++) checksum += C[i];

        FILE *fout = fopen(output_csv, "a");
        if (fout) {
            fprintf(fout, "MPI,%d,%d,%.6f\n", n, size, elapsed);
            fclose(fout);
        } else {
            perror("Avertissement : écriture du CSV impossible");
        }
        printf("[MPI - %d procs] N=%d | Temps: %.6f s | Checksum: %.6e\n", size, n, elapsed, checksum);
        free(A); free(C);
    }

    free(B); free(local_A); free(local_C);
    MPI_Finalize();
    return 0;
}
