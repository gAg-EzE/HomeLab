/* Test de bout en bout NFS + Slurm + MPI : chaque processus affiche son identité
 * et écrit un fichier résultat dans /shared (visible depuis toutes les machines). */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);

    int rank, size;
    char hostname[256];

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    gethostname(hostname, sizeof(hostname));

    printf("Salut ! Je suis le processus %d/%d sur la machine %s\n",
           rank, size, hostname);

    /* Chaque processus écrit son propre fichier dans /shared */
    char filename[512];
    snprintf(filename, sizeof(filename), "/shared/resultat_rank%d.txt", rank);

    FILE *f = fopen(filename, "w");
    if (f) {
        fprintf(f, "Processus %d sur %d - machine : %s\n", rank, size, hostname);
        fclose(f);
    } else {
        perror("Erreur : écriture dans /shared impossible");
    }

    MPI_Barrier(MPI_COMM_WORLD);

    /* Seul le processus 0 affiche le résumé */
    if (rank == 0) {
        printf("\nTous les processus ont terminé. Fichiers écrits dans /shared/\n");
    }

    MPI_Finalize();
    return 0;
}
