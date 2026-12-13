/* enseignant.h — Gestion CRUD de la liste chaînée d'enseignants. */
#ifndef ENSEIGNANT_H
#define ENSEIGNANT_H

#include "structures.h"

/* --- Création / ajout -------------------------------------------- */

/* Alloue et initialise un enseignant ; nbSurveillances = 0. */
Enseignant *creerEnseignant(int id, const char *nom, const char *prenom);

/* Insère nouveau en tête de liste ; retourne la nouvelle tête. */
Enseignant *ajouterEnseignant(Enseignant *tete, Enseignant *nouveau);

/* --- Recherche ---------------------------------------------------- */

/* Cherche par id ; retourne le pointeur ou NULL. */
Enseignant *rechercherEnseignant(Enseignant *tete, int id);

/* --- Modification ------------------------------------------------- */

/* Modifie nom et prénom de l'enseignant identifié par id. */
void modifierEnseignant(Enseignant *tete, int id,
                         const char *nom, const char *prenom);

/* --- Suppression -------------------------------------------------- */

/* Retire l'enseignant de la liste et libère son nœud.
 * Retourne la nouvelle tête. */
Enseignant *supprimerEnseignant(Enseignant *tete, int id);

/* --- Affichage / libération --------------------------------------- */

void afficherEnseignants(Enseignant *tete);

void libererEnseignants(Enseignant *tete);

/* --- Utilitaire --------------------------------------------------- */

/* Retourne max(id existants) + 1, ou 1 si la liste est vide. */
int genererIdEnseignant(Enseignant *tete);

#endif /* ENSEIGNANT_H */
