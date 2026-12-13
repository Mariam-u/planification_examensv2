/* fichier.h — Chargement et sauvegarde des fichiers texte du dossier data/
 * Séparateur : point-virgule (;). Un enregistrement par ligne.
 * Lignes vides ou mal formées : ignorées avec avertissement stderr. */
#ifndef FICHIER_H
#define FICHIER_H

#include "structures.h"

/* ------------------------------------------------------------------ */
/*  Chargement                                                         */
/* ------------------------------------------------------------------ */

/* Charge data/etudiants.txt → liste chaînée. */
Etudiant  *chargerEtudiants(const char *fichier);

/* Charge data/enseignants.txt → liste chaînée. */
Enseignant *chargerEnseignants(const char *fichier);

/* Charge data/modules.txt → liste chaînée (inscrits vides au départ). */
Module    *chargerModules(const char *fichier);

/* Charge data/salles.txt → tableau dynamique ; *nb mis à jour. */
Salle     *chargerSalles(const char *fichier, int *nb);

/* Charge data/creneaux.txt → tableau dynamique ; *nb mis à jour. */
Creneau   *chargerCreneaux(const char *fichier, int *nb);

/* Charge data/inscriptions.txt et remplit les listes inscrits des modules.
 * Pré-requis : chargerModules et chargerEtudiants doivent être appelés avant. */
void chargerInscriptions(const char *fichier, Module *modules,
                           Etudiant *etudiants);

/* ------------------------------------------------------------------ */
/*  Sauvegarde                                                         */
/* ------------------------------------------------------------------ */

void sauvegarderEtudiants(const char *fichier, Etudiant *tete);

void sauvegarderEnseignants(const char *fichier, Enseignant *tete);

void sauvegarderModules(const char *fichier, Module *tete);

void sauvegarderSalles(const char *fichier, Salle *tab, int nb);

void sauvegarderCreneaux(const char *fichier, Creneau *tab, int nb);

/* Reconstruit inscriptions.txt à partir des listes inscrits de chaque module. */
void sauvegarderInscriptions(const char *fichier, Module *modules);

#endif /* FICHIER_H */
