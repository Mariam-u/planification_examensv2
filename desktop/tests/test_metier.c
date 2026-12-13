/* test_metier.c — Tests unitaires de la couche SQLite + métier :
 * - import depuis ../planification_examens/data
 * - CRUD étudiants, modules, salles, surveillants
 * - détection des 4 types de conflits (capacité, salle, étudiant, surveillant)
 * - génération automatique sans conflit
 * - filtres jour/semaine/mois + exports CSV & PDF */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "structures.h"
#include "database.h"
#include "filiere.h"
#include "auth.h"
#include "etudiant.h"
#include "module.h"
#include "salle.h"
#include "surveillant.h"
#include "examen.h"

int main(void) {
    const char *db_path = "build/test_metier.db";
    remove(db_path);

    printf("=== TESTS METIER & SQLITE ===\n");
    sqlite3 *db = db_ouvrir(db_path);
    assert(db != NULL);

    /* 1. Les 7 filieres ENSAH sont creees automatiquement avec leurs listes dediees */
    Filiere *fils = filiere_lister(db, 1);
    int nb_fils = 0;
    for (Filiere *f = fils; f != NULL; f = f->suivant) {
        nb_fils++;
        assert(f->nb_etudiants == 5);
        assert(f->etudiants != NULL);
        /* Verifier que chaque etudiant de f->etudiants appartient bien a f->code */
        for (Etudiant *e = f->etudiants; e != NULL; e = e->suivant) {
            assert(strcmp(e->filiere, f->code) == 0);
        }
    }
    assert(nb_fils == 7);
    filiere_liberer_liste(fils);

    /* Suppression des fictifs sur GM et remplacement par vrai etudiant */
    assert(filiere_supprimer_fictifs(db, "GM") == 5);
    Etudiant *gm_apres = filiere_lister_etudiants(db, "GM", NULL);
    assert(gm_apres == NULL);

    DashboardStats st = db_obtenir_stats(db);
    assert(st.total_etudiants == 30 && st.total_modules == 28 && st.total_examens == 0);

    /* Verifier que chaque filiere a exactement 4 modules */
    const char *codes7[7] = {"GI","ID","TDIA","GC","GEER","GEE","GM"};
    for (int i = 0; i < 7; i++) {
        Module *mf = module_lister(db, NULL, codes7[i], 0);
        int cm = 0;
        for (Module *c = mf; c != NULL; c = c->suivant) cm++;
        assert(cm == 4);
        module_liberer_liste(mf);
    }

    /* 2. Import depuis ../planification_examens/data */
    char resume[256];
    int total = db_importer_dossier_texte(db, "../planification_examens/data",
                                          resume, sizeof(resume));
    printf("[1] %s\n", resume);
    assert(total > 0);
    st = db_obtenir_stats(db);
    assert(st.total_etudiants == 50);
    assert(st.total_modules   == 33);
    assert(st.total_salles    == 3);

    /* Idempotence : ré-import = 0 doublon */
    int total2 = db_importer_dossier_texte(db, "../planification_examens/data",
                                           resume, sizeof(resume));
    assert(total2 == 0);

    /* 3. CRUD Étudiants */
    char err[256];
    Etudiant nouv = {0, "R999000", "Ziani", "Amina", "GINF", 2, 0, NULL};
    int id_etu = etudiant_ajouter(db, &nouv, err, sizeof(err));
    assert(id_etu > 0);
    /* CNE dupliqué rejeté */
    assert(etudiant_ajouter(db, &nouv, err, sizeof(err)) == -1);
    Etudiant *liste_e = etudiant_lister(db, "Ziani", NULL, 0, 1);
    assert(liste_e != NULL && strcmp(liste_e->cne, "R999000") == 0);
    etudiant_liberer_liste(liste_e);
    assert(etudiant_supprimer(db, id_etu) == 1);

    /* 4. Vérification des 4 types de conflits */
    printf("[2] Verification des 4 regles de conflits...\n");
    Salle petite = {0, "Petite Salle", 3, 1, 0, NULL};
    int id_petite = salle_ajouter(db, &petite, err, sizeof(err));
    assert(id_petite > 0);

    /* Recuperer les IDs des modules GINF importes (Algo=8, Analyse=8, Reseaux=2) */
    int id_algo = 0, id_analyse = 0, id_reseaux = 0;
    Module *m_ginf = module_lister(db, NULL, "GINF", 0);
    for (Module *c = m_ginf; c != NULL; c = c->suivant) {
        if (strcmp(c->nom, "Algorithmique") == 0)        id_algo    = c->id;
        if (strcmp(c->nom, "Analyse mathematique") == 0) id_analyse = c->id;
        if (strcmp(c->nom, "Reseaux") == 0)              id_reseaux = c->id;
    }
    module_liberer_liste(m_ginf);
    assert(id_algo > 0 && id_analyse > 0 && id_reseaux > 0);

    /* Programmer Algorithmique (8 inscrits) dans Amphi A (id=1, 120 places) avec Surveillant 1 */
    Examen ex1;
    memset(&ex1, 0, sizeof(ex1));
    ex1.id_module = id_algo;
    ex1.id_salle  = 1;
    strcpy(ex1.date_exam,   "2027-06-15");
    strcpy(ex1.heure_debut, "09:00");
    strcpy(ex1.heure_fin,   "11:00");
    ex1.nb_surveillants = 1;
    ex1.ids_surveillants[0] = 1;

    char rapport[512];
    int id_ex1 = examen_ajouter(db, &ex1, rapport, sizeof(rapport));
    assert(id_ex1 > 0);

    /* Conflit 1 : Capacité dépassée (Analyse a 8 inscrits > Petite Salle 3 places) */
    Examen ex_cap = ex1;
    ex_cap.id_module = id_analyse;
    ex_cap.id_salle  = id_petite;
    strcpy(ex_cap.heure_debut, "14:00");
    strcpy(ex_cap.heure_fin,   "16:00");
    ex_cap.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_cap, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Capacite depassee") != NULL);

    /* Conflit 2 : Salle déjà occupée (Reseaux isolé dans Amphi A même horaire) */
    Examen ex_salle = ex1;
    ex_salle.id_module = id_reseaux;
    ex_salle.id_salle  = 1;
    ex_salle.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_salle, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Conflit salle") != NULL);

    /* Conflit 3 : Étudiant commun (Analyse partage étudiants 1..4 avec Algo) */
    Examen ex_etu = ex1;
    ex_etu.id_module = id_analyse;
    ex_etu.id_salle  = 2; /* Salle B1 (40 places) */
    ex_etu.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_etu, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Conflit etudiant") != NULL);

    /* Conflit 4 : Surveillant occupé (Reseaux isolé, Salle B1 libre, mais Surveillant 1 pris) */
    Examen ex_surv = ex1;
    ex_surv.id_module = id_reseaux;
    ex_surv.id_salle  = 2;
    ex_surv.ids_surveillants[0] = 1;
    assert(examen_verifier_conflits(db, &ex_surv, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Conflit surveillant") != NULL);

    /* Aucun conflit : Reseaux isolé, Salle B1, Surveillant 2 sur même créneau -> OK */
    ex_surv.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_surv, -1, rapport, sizeof(rapport)) == 0);

    /* 5. Génération automatique pour les 32 modules restants */
    printf("[3] Generation automatique...\n");
    int crees = examen_generer_automatique(db, "2027-06-15", 15, rapport, sizeof(rapport));
    printf("  %s\n", rapport);
    assert(crees == 32);

    /* 6. Filtres jour / semaine / mois & exports CSV / PDF */
    Examen *tous = examen_lister(db, PERIODE_TOUT, NULL);
    int n_ex = 0;
    for (Examen *c = tous; c != NULL; c = c->suivant) n_ex++;
    assert(n_ex == 33);

    Examen *mois = examen_lister(db, PERIODE_MOIS, "2027-06-01");
    assert(mois != NULL);
    examen_liberer_liste(mois);

    assert(examen_exporter_csv(tous, "build/test_planning.csv") == 1);
    assert(examen_exporter_pdf(tous, "build/test_planning.pdf") == 1);
    examen_liberer_liste(tous);

    FILE *fc = fopen("build/test_planning.csv", "rb");
    FILE *fp = fopen("build/test_planning.pdf", "rb");
    assert(fc != NULL && fp != NULL);
    fclose(fc); fclose(fp);

    /* 7. Tests d'authentification (admin par defaut + changement mot de passe) */
    printf("[4] Tests d'authentification Admin...\n");
    Utilisateur u;
    assert(auth_connecter(db, "admin", "mauvais", &u, err, sizeof(err)) == 0);
    assert(auth_connecter(db, "admin", "admin123", &u, err, sizeof(err)) == 1);
    assert(u.role == ROLE_ADMIN);
    assert(auth_changer_mot_de_passe(db, u.id, "faux", "nouveau1", err, sizeof(err)) == 0);
    assert(auth_changer_mot_de_passe(db, u.id, "admin123", "ensah2027", err, sizeof(err)) == 1);
    assert(auth_connecter(db, "admin", "admin123", &u, err, sizeof(err)) == 0);
    assert(auth_connecter(db, "admin", "ensah2027", &u, err, sizeof(err)) == 1);

    db_fermer(db);
    remove(db_path);
    remove("build/test_planning.csv");
    remove("build/test_planning.pdf");
    printf("=== TOUS LES TESTS METIER ONT REUSSI ===\n");
    return 0;
}
