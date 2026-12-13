/* module.h — Gestion CRUD de la liste chaînée de modules.
 * La liste inscrits contient des COPIES d'étudiants (voir structures.h). */
#ifndef MODULE_H
#define MODULE_H

#include "structures.h"

/* --- Création / ajout -------------------------------------------- */

/* Alloue et initialise un module (inscrits = NULL, nbInscrits = 0). */
Module *creerModule(int id, const char *nom, const char *filiere,
                     int semestre, int duree, int idEnseignant);

/* Insère nouveau en tête de liste ; retourne la nouvelle tête. */
Module *ajouterModule(Module *tete, Module *nouveau);

/* --- Recherche ---------------------------------------------------- */

/* Cherche par id ; retourne le pointeur ou NULL. */
Module *rechercherModule(Module *tete, int id);

/* --- Modification ------------------------------------------------- */

void modifierModule(Module *tete, int id, const char *nom,
                     const char *filiere, int semestre, int duree,
                     int idEnseignant);

/* --- Suppression -------------------------------------------------- */

/* Retire le module, libère sa liste inscrits et son nœud.
 * Retourne la nouvelle tête. */
Module *supprimerModule(Module *tete, int id);

/* --- Inscriptions ------------------------------------------------- */

/* Ajoute une copie de *e dans m->inscrits et incrémente m->nbInscrits.
 * (Contrat Manar : prototype figé.) */
void inscrireEtudiant(Module *m, Etudiant *e);

/* Retire l'étudiant idEtudiant de m->inscrits et décrémente nbInscrits. */
void desinscrireEtudiant(Module *m, int idEtudiant);

/* --- Affichage / libération --------------------------------------- */

void afficherModules(Module *tete);

/* Libère toute la liste de modules et leurs listes inscrits. */
void libererModules(Module *tete);

/* --- Utilitaire --------------------------------------------------- */

int genererIdModule(Module *tete);

#endif /* MODULE_H */
