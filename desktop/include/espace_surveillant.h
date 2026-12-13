/* espace_surveillant.h — Espace Surveillant complet (GTK4 + Cairo + SQLite3).
 * Permet de consulter le planning de surveillance, visualiser le plan des salles,
 * gérer l'émargement des étudiants, signaler des incidents et exporter le PV en PDF. */
#ifndef ESPACE_SURVEILLANT_H
#define ESPACE_SURVEILLANT_H

#include <gtk/gtk.h>
#include <sqlite3.h>
#include "structures.h"
#include "auth.h"

struct AppUI;

typedef struct EspaceSurveillantUI EspaceSurveillantUI;

/* Construit l'interface de l'Espace Surveillant (sidebar + GtkStack 4 onglets). */
GtkWidget *espace_surveillant_creer(struct AppUI *app_ui, GCallback on_logout_cb);

/* Charge la session du surveillant connecté (isolée sur id_surveillant),
 * crée les tables emargements / incidents_examen si absentes, et rafraîchit l'UI. */
void espace_surveillant_charger_session(struct AppUI *app_ui, const Utilisateur *user);

/* Réinitialise la session et arrête proprement le timer GLib lors de la déconnexion. */
void espace_surveillant_reinitialiser(struct AppUI *app_ui);

/* Libère la structure interne lors de la fermeture de l'application. */
void espace_surveillant_liberer(struct AppUI *app_ui);

#endif /* ESPACE_SURVEILLANT_H */
