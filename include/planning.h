/* planning.h — Contrat d'interface avec la Partie B (Manar).
 * CE FICHIER SERA REMPLACÉ par l'implémentation de Manar lors de la fusion.
 * Ne pas modifier les prototypes sans accord des deux binômes. */
#ifndef PLANNING_H
#define PLANNING_H

#include "structures.h"

/* Génère le planning anti-conflit (graphe + Welsh-Powell).
 * Partie B : Manar. */
void genererPlanning(Module *modules, Salle *salles, int nbSalles,
                      Creneau *creneaux, int nbCreneaux,
                      Enseignant *enseignants);

/* Affiche le planning généré dans la console. */
void afficherPlanning(void);

/* Exporte le planning dans le fichier indiqué (output/). */
void exporterPlanning(const char *fichier);

#endif /* PLANNING_H */
