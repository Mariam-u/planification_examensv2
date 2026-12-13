/* examen.h — Planification des examens, détection de conflits,
 * génération automatique, filtres jour/semaine/mois, export CSV & PDF. */
#ifndef EXAMEN_H
#define EXAMEN_H

#include <sqlite3.h>
#include "structures.h"

typedef enum FiltrePeriode {
    PERIODE_TOUT = 0,
    PERIODE_JOUR,
    PERIODE_SEMAINE,
    PERIODE_MOIS
} FiltrePeriode;

/* Vérifie les 4 règles de conflit avant création ou modification :
 *  1) Étudiant inscrit ayant déjà un examen sur ce créneau
 *  2) Salle déjà occupée (ou marquée indisponible)
 *  3) Surveillant déjà affecté sur ce créneau
 *  4) Effectif inscrit > capacité de la salle
 * Retourne 0 si aucun conflit, > 0 (nombre de conflits) sinon.
 * Remplit rapport avec le détail lisible pour l'utilisateur. */
int examen_verifier_conflits(sqlite3 *db, const Examen *ex, int ignorer_id,
                             char *rapport, size_t taille_rapport);

/* Ajoute un examen après vérification des conflits.
 * Retourne le nouvel ID (> 0), ou -1 si conflit/erreur (raison dans rapport). */
int examen_ajouter(sqlite3 *db, const Examen *ex, char *rapport, size_t taille_rapport);

/* Modifie l'examen ex->id après vérification des conflits.
 * Retourne 1 si succès, 0 si conflit/erreur. */
int examen_modifier(sqlite3 *db, const Examen *ex, char *rapport, size_t taille_rapport);

/* Supprime l'examen id (et ses affectations de surveillants). */
int examen_supprimer(sqlite3 *db, int id);

/* Liste les examens selon la période et la date de référence (YYYY-MM-DD). */
Examen *examen_lister(sqlite3 *db, FiltrePeriode periode, const char *date_ref);

/* Liste les examens affectés à une salle donnée. */
Examen *examen_lister_par_salle(sqlite3 *db, int id_salle);

void examen_liberer_liste(Examen *tete);

/* Génération automatique du planning sans conflit pour tous les modules
 * non encore programmés, à partir de date_debut (YYYY-MM-DD) sur nb_jours.
 * Utilise une heuristique par degré de conflit / effectif décroissant.
 * Retourne le nombre d'examens créés (et remplit rapport). */
int examen_generer_automatique(sqlite3 *db, const char *date_debut, int nb_jours,
                               char *rapport, size_t taille_rapport);

/* Exporte la liste d'examens au format CSV (UTF-8 avec BOM pour Excel). */
int examen_exporter_csv(const Examen *liste, const char *chemin_fichier);

/* Exporte la liste d'examens au format PDF vectoriel (via Cairo PDF). */
int examen_exporter_pdf(const Examen *liste, const char *chemin_fichier);

#endif /* EXAMEN_H */
