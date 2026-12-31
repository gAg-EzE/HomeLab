#include <stdio.h>
#include <stdlib.h>

static void generate_data(const char *filename, int n) {
    FILE *f = fopen(filename, "w");
    if (!f) {
        perror("Erreur d'ouverture du fichier de données");
        exit(EXIT_FAILURE);
    }

    fprintf(f, "%d\n", n);

    /* Matrice A */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            fprintf(f, "%.4f ", (i + 1) * 1.5 + (j + 1) * 0.2);
        }
        fprintf(f, "\n");
    }

    /* Matrice B */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            fprintf(f, "%.4f ", (i + 1) * 0.5 - (j + 1) * 0.1);
        }
        fprintf(f, "\n");
    }

    fclose(f);
}

int main(int argc, char *argv[]) {
    int n = (argc > 1) ? atoi(argv[1]) : 512;
    if (n <= 0) {
        fprintf(stderr, "Usage : %s [N]  (N entier > 0, défaut 512)\n", argv[0]);
        return 1;
    }
    generate_data("matrices.dat", n);
    printf("[DataGen] Fichier matrices.dat généré (N=%d)\n", n);
    return 0;
}
