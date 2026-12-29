/* interface.h — Interface graphique GTK4 complète (Modern Dashboard UI)
 * Connectée à SQLite et à tous les modules métier (CRUD, conflits, exports). */
#ifndef INTERFACE_H
#define INTERFACE_H

#include <gtk/gtk.h>
#include <sqlite3.h>
#include "structures.h"
#include "auth.h"

typedef enum PageId {
    PAGE_DASHBOARD = 0,
    PAGE_FILIERES,
    PAGE_ETUDIANTS,
    PAGE_MODULES,
    PAGE_SALLES,
    PAGE_SURVEILLANTS,
    PAGE_PLANIFICATION,
    PAGE_GENERATION
} PageId;

/* Capacités maximales des sélecteurs dynamiques de l'UI */
#define MAX_UI_ITEMS 512

/* Déclarations anticipées des espaces Étudiant et Surveillant */
struct EspaceEtudiantUI;
struct EspaceSurveillantUI;

typedef struct AppUI {
    GtkApplication  *app;
    sqlite3         *db;
    Utilisateur      utilisateur_courant;
    GtkWidget       *fenetre;
    GtkWidget       *pile_racine;     /* "login" <-> "admin_app" <-> "student_app" <-> "surveillant_app" */
    GtkWidget       *pile_pages;
    GtkWidget       *titre_page;
    GtkWidget       *sous_titre_page;
    GtkWidget       *badge_db;
    GtkWidget       *boutons_nav[8];
    GtkWidget       *admin_user_lbl;

    /* --- Vue Connexion (Authentification) --- */
    RoleUtilisateur  login_role_sel;
    GtkWidget       *login_role_admin;
    GtkWidget       *login_role_etudiant;
    GtkWidget       *login_role_surveillant;
    GtkWidget       *login_info_role;
    GtkWidget       *login_user_lbl;
    GtkWidget       *login_user;
    GtkWidget       *login_pass;
    GtkWidget       *login_msg;

    /* --- Espaces Étudiant & Surveillant (Manar) --- */
    struct EspaceEtudiantUI    *espace_etudiant;
    struct EspaceSurveillantUI *espace_surveillant;

    /* --- Page Tableau de bord --- */
    GtkWidget *val_etudiants;
    GtkWidget *val_modules;
    GtkWidget *val_examens;
    GtkWidget *val_salles;
    GtkWidget *val_a_venir;
    GtkWidget *zone_graph_dates;
    GtkWidget *zone_graph_modules;
    GtkWidget *lbl_import_info;

    /* --- Page Filières ENSAH (7 filières) --- */
    GtkWidget *fil_cartes[7];
    GtkWidget *fil_compteurs[7];
    char       fil_codes[7][MAX_FILIERE];
    char       fil_noms[7][100];
    int        fil_index_sel;
    GtkWidget *fil_titre_liste;
    GtkWidget *fil_recherche;
    GtkWidget *fil_liste;
    GtkWidget *fil_etu_cne;
    GtkWidget *fil_etu_nom;
    GtkWidget *fil_etu_prenom;
    GtkWidget *fil_etu_filiere;
    GtkWidget *fil_etu_niveau;
    GtkWidget *fil_msg;
    int        fil_etu_id_sel;
    GtkSizeGroup *fil_sg[5];

    /* --- Page Étudiants --- */
    GtkWidget *etu_recherche;
    GtkWidget *etu_filtre_filiere;
    GtkWidget *etu_filtre_niveau;
    GtkWidget *etu_tri_alpha;
    GtkWidget *etu_liste;
    GtkWidget *etu_cne;
    GtkWidget *etu_nom;
    GtkWidget *etu_prenom;
    GtkWidget *etu_filiere;
    GtkWidget *etu_niveau;
    GtkWidget *etu_msg;
    int        etu_id_sel;
    GtkSizeGroup *etu_sg[6];

    /* --- Page Modules --- */
    GtkWidget *mod_recherche;
    GtkWidget *mod_filtre_filiere;
    GtkWidget *mod_filtre_niveau;
    GtkWidget *mod_liste;
    GtkWidget *mod_nom;
    GtkWidget *mod_filiere;
    GtkWidget *mod_niveau;
    GtkWidget *mod_semestre;
    GtkWidget *mod_duree;
    GtkWidget *mod_msg;
    int        mod_id_sel;
    GtkSizeGroup *mod_sg[6];

    /* --- Page Salles --- */
    GtkWidget *sal_dispo_seulement;
    GtkWidget *sal_liste;
    GtkWidget *sal_nom;
    GtkWidget *sal_capacite;
    GtkWidget *sal_dispo;
    GtkWidget *sal_msg;
    GtkWidget *sal_examens_liste;
    int        sal_id_sel;
    GtkSizeGroup *sal_sg[5];

    /* --- Page Surveillants --- */
    GtkWidget *surv_recherche;
    GtkWidget *surv_liste;
    GtkWidget *surv_nom;
    GtkWidget *surv_prenom;
    GtkWidget *surv_email;
    GtkWidget *surv_msg;
    int        surv_id_sel;
    GtkSizeGroup *surv_sg[5];

    /* --- Page Planification --- */
    GtkWidget *ex_combo_module;
    GtkWidget *ex_combo_salle;
    GtkWidget *ex_date;
    GtkWidget *ex_debut;
    GtkWidget *ex_fin;
    GtkWidget *ex_surv_box;
    GtkWidget *ex_conflit_lbl;
    GtkWidget *ex_periode;
    GtkWidget *ex_date_ref;
    GtkWidget *ex_filtre_filiere;
    GtkWidget *ex_edt_scroll;
    int        ex_id_sel;
    int        ex_mod_ids[MAX_UI_ITEMS];
    int        ex_mod_count;
    int        ex_sal_ids[MAX_UI_ITEMS];
    int        ex_sal_count;
    int        ex_surv_ids[MAX_UI_ITEMS];
    GtkWidget *ex_surv_checks[MAX_UI_ITEMS];
    int        ex_surv_count;

    /* --- Page Génération & Export --- */
    GtkWidget *gen_date_debut;
    GtkWidget *gen_nb_jours;
    GtkWidget *gen_filtre_filiere;
    GtkWidget *gen_rapport_lbl;
    GtkWidget *gen_edt_scroll;
} AppUI;

void interface_activer(GtkApplication *app, gpointer user_data);
void interface_aller_page(AppUI *ui, PageId page);
void interface_rafraichir_tout(AppUI *ui);

#endif /* INTERFACE_H */
