/* liste.h — Gestion CRUD de la liste chaînée d'étudiants.
 * Les copies d'étudiants dans les modules sont gérées ici lors des suppressions. */
#ifndef LISTE_H
#define LISTE_H

#include "structures.h"

/* --- Création / ajout -------------------------------------------- */

/* Alloue et initialise un nouvel étudiant ; retourne NULL si malloc échoue. */
Etudiant *creerEtudiant(int id, const char *cne, const char *nom,
                         const char *prenom, const char *filiere, int niveau);

/* Insère nouveau en tête de liste ; retourne la nouvelle tête. */
Etudiant *ajouterEtudiant(Etudiant *tete, Etudiant *nouveau);

/* --- Recherche ---------------------------------------------------- */

/* Cherche par id ; retourne le pointeur ou NULL. */
Etudiant *rechercherEtudiant(Etudiant *tete, int id);

/* Cherche par CNE (linéaire) ; retourne le pointeur ou NULL. */
Etudiant *rechercherEtudiantParCNE(Etudiant *tete, const char *cne);

/* --- Modification ------------------------------------------------- */

/* Modifie les champs de l'étudiant identifié par id.
 * N'affecte pas les copies dans les modules (elles reflètent l'état d'inscription). */
void modifierEtudiant(Etudiant *tete, int id, const char *nom,
                       const char *prenom, const char *filiere, int niveau);

/* --- Suppression -------------------------------------------------- */

/* Supprime l'étudiant (id) de la liste principale ET de toutes les listes
 * inscrits des modules. Retourne la nouvelle tête de liste principale. */
Etudiant *supprimerEtudiant(Etudiant *tete, int id, Module *modules);

/* --- Affichage / libération --------------------------------------- */

void afficherEtudiants(Etudiant *tete);

/* Libère toute la liste principale (ne touche pas aux copies dans les modules). */
void libererEtudiants(Etudiant *tete);

/* --- Utilitaire --------------------------------------------------- */

/* Retourne max(id existants) + 1, ou 1 si la liste est vide. */
int genererIdEtudiant(Etudiant *tete);

#endif /* LISTE_H */
