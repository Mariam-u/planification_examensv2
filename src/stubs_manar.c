/* stubs_manar.c — Stubs temporaires de la Partie B (Manar).
 * À SUPPRIMER lors de la fusion avec le code de Manar. */
#include <stdio.h>
#include "planning.h"

void genererPlanning(Module *modules, Salle *salles, int nbSalles,
                     Creneau *creneaux, int nbCreneaux,
                     Enseignant *enseignants) {
    (void)modules;
    (void)salles;
    (void)nbSalles;
    (void)creneaux;
    (void)nbCreneaux;
    (void)enseignants;
    printf("\n  [Partie B - Manar] Generation du planning : fonctionnalite a venir.\n");
}

void afficherPlanning(void) {
    printf("\n  [Partie B - Manar] Consultation du planning : fonctionnalite a venir.\n");
}

void exporterPlanning(const char *fichier) {
    printf("\n  [Partie B - Manar] Export du planning vers '%s' : fonctionnalite a venir.\n",
           (fichier != NULL && fichier[0] != '\0') ? fichier : "output/planning.txt");
}
