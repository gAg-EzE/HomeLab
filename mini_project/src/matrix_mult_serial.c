#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* Lit count valeurs dans f ; retourne 0 si OK, -1 sinon. */
static int read_values(FILE *f, double *dst, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (fscanf(f, "%lf", &dst[i]) != 1) return -1;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    const char *input_file = (argc > 1) ? argv[1] : "matrices.dat";
    const char *output_csv = (argc > 2) ? argv[2] : "results.csv";

    FILE *f = fopen(input_file, "r");
    if (!f) {
        perror("Erreur ouverture du fichier de données");
        return 1;
    }

    int n;
    if (fscanf(f, "%d", &n) != 1 || n <= 0) {
        fprintf(stderr, "Erreur : taille N invalide dans %s\n", input_file);
        fclose(f);
        return 1;
    }

    size_t count = (size_t)n * (size_t)n;
    double *A = malloc(count * sizeof(double));
    double *B = malloc(count * sizeof(double));
    double *C = calloc(count, sizeof(double));
    if (!A || !B || !C) {
        fprintf(stderr, "Erreur : allocation mémoire impossible (N=%d)\n", n);
        fclose(f);
        free(A); free(B); free(C);
        return 1;
    }

    if (read_values(f, A, count) != 0 || read_values(f, B, count) != 0) {
        fprintf(stderr, "Erreur : %s est incomplet ou corrompu (attendu %zu valeurs par matrice)\n",
                input_file, count);
        fclose(f);
        free(A); free(B); free(C);
        return 1;
    }
    fclose(f);

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    /* Ordre i-k-j : accès contigus à B et C, favorable au cache */
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            double a = A[(size_t)i * n + k];
            for (int j = 0; j < n; j++) {
                C[(size_t)i * n + j] += a * B[(size_t)k * n + j];
            }
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    double checksum = 0.0;
    for (size_t i = 0; i < count; i++) checksum += C[i];

    FILE *fout = fopen(output_csv, "a");
    if (fout) {
        fprintf(fout, "Séquentiel,%d,1,%.6f\n", n, elapsed);
        fclose(fout);
    } else {
        perror("Avertissement : écriture du CSV impossible");
    }

    printf("[Séquentiel] N=%d | Temps: %.6f s | Checksum: %.6e\n", n, elapsed, checksum);
    free(A); free(B); free(C);
    return 0;
}
