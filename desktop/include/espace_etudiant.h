/* espace_etudiant.h — Portail Étudiant complet en lecture seule (GTK4 + SQLite3).
 * Toutes les requêtes sont strictement isolées sur l'étudiant connecté (CNE/id/filière/niveau). */
#ifndef ESPACE_ETUDIANT_H
#define ESPACE_ETUDIANT_H

#include <gtk/gtk.h>
#include <sqlite3.h>
#include "structures.h"
#include "auth.h"

/* Déclaration anticipée pour éviter toute dépendance circulaire avec interface.h */
struct AppUI;

typedef struct EspaceEtudiantUI EspaceEtudiantUI;

/* Construit l'ensemble de l'interface Espace Étudiant (3 colonnes + stack).
 * Le callback de déconnexion revient vers la vue de connexion de AppUI. */
GtkWidget *espace_etudiant_creer(struct AppUI *app_ui, GCallback on_logout_cb);

/* Charge la session de l'étudiant connecté (strictement isolée par id_etudiant)
 * et rafraîchit toutes les vues de l'Espace Étudiant. */
void espace_etudiant_charger_session(struct AppUI *app_ui, const Utilisateur *user);

/* Réinitialise l'état de l'Espace Étudiant lors de la déconnexion. */
void espace_etudiant_reinitialiser(struct AppUI *app_ui);

/* Libère la structure interne associée à l'Espace Étudiant. */
void espace_etudiant_liberer(struct AppUI *app_ui);

#endif /* ESPACE_ETUDIANT_H */
