/* test_metier.c — Tests unitaires de la couche SQLite + métier :
 * - import depuis ../data
 * - CRUD étudiants, modules, salles, surveillants (CNE & codes)
 * - détection des 4 types de conflits (capacité, salle, étudiant, surveillant)
 * - génération automatique sans conflit
 * - filtres jour/semaine/mois + exports CSV & PDF
 * - authentification Admin / Étudiant / Surveillant */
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
        for (Etudiant *e = f->etudiants; e != NULL; e = e->suivant) {
            assert(strcmp(e->filiere, f->code) == 0);
            assert(e->niveau >= 1 && e->niveau <= 3);
        }
    }
    assert(nb_fils == 7);
    filiere_liberer_liste(fils);

    /* Suppression des fictifs sur GM */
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

    /* 2. Import depuis ../data */
    char resume[256];
    int total = db_importer_dossier_texte(db, "../data", resume, sizeof(resume));
    printf("[1] %s\n", resume);
    assert(total > 0);
    st = db_obtenir_stats(db);
    assert(st.total_etudiants >= 180);
    assert(st.total_modules   >= 50);
    assert(st.total_salles    == 12);

    /* Idempotence : re-import = 0 doublon */
    int total2 = db_importer_dossier_texte(db, "../data", resume, sizeof(resume));
    assert(total2 == 0);

    /* 3. Normalisation / validation CNE + CRUD Etudiants + code Surveillant */
    char cne_tmp[MAX_CNE] = " m9990001 ";
    etudiant_normaliser_cne(cne_tmp);
    assert(strcmp(cne_tmp, "M9990001") == 0);
    assert(etudiant_cne_est_valide(cne_tmp) == 1);
    assert(etudiant_cne_est_valide("M12345678") == 1);
    assert(etudiant_cne_est_valide("ENSAH-GI-001") == 0);

    char code_sv[MAX_NOM];
    surveillant_generer_code("El Amrani", "Salma", code_sv, sizeof(code_sv));
    assert(strcmp(code_sv, "elamrani.salma") == 0);

    char err[256];
    Etudiant nouv = {0, "M9990001", "Ziani", "Amina", "GI", 2, 0, NULL};
    int id_etu = etudiant_ajouter(db, &nouv, err, sizeof(err));
    assert(id_etu > 0);
    /* CNE duplique rejete */
    assert(etudiant_ajouter(db, &nouv, err, sizeof(err)) == -1);
    Etudiant *liste_e = etudiant_lister(db, "Ziani", NULL, 0, 1);
    assert(liste_e != NULL && strcmp(liste_e->cne, "M9990001") == 0);
    etudiant_liberer_liste(liste_e);

    /* 4. Verification des 4 types de conflits (jeu dedie independant) */
    printf("[2] Verification des 4 regles de conflits...\n");
    Salle petite = {0, "Petite Salle Test", 2, 1, 0, NULL};
    int id_petite = salle_ajouter(db, &petite, err, sizeof(err));
    assert(id_petite > 0);

    Module ma = {0, "Test Algo Conflit",    "GI", 1, 1, 120, 0, NULL};
    Module mb = {0, "Test Analyse Conflit", "GI", 1, 1, 120, 0, NULL};
    Module mc = {0, "Test Reseau Isole",    "GI", 2, 3, 120, 0, NULL};
    int id_algo    = module_ajouter(db, &ma, err, sizeof(err));
    int id_analyse = module_ajouter(db, &mb, err, sizeof(err));
    int id_reseaux = module_ajouter(db, &mc, err, sizeof(err));
    assert(id_algo > 0 && id_analyse > 0 && id_reseaux > 0);

    /* Inscrire des etudiants reels : 3 en commun (Algo + Analyse), 1 isole (Reseau) */
    Etudiant *ech = etudiant_lister(db, NULL, "GI", 0, 1);
    int ids_e[4] = {0};
    int k_e = 0;
    for (Etudiant *p = ech; p != NULL && k_e < 4; p = p->suivant) ids_e[k_e++] = p->id;
    etudiant_liberer_liste(ech);
    assert(k_e == 4);
    for (int i = 0; i < 3; i++) {
        assert(module_inscrire_etudiant(db, id_algo,    ids_e[i]) == 1);
        assert(module_inscrire_etudiant(db, id_analyse, ids_e[i]) == 1);
    }
    assert(module_inscrire_etudiant(db, id_reseaux, ids_e[3]) == 1);

    /* Programmer Test Algo dans Salle 1 (Amphi A, 120 places) avec Surveillant 1 */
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

    /* Conflit 1 : Capacite depassee (3 inscrits > Petite Salle 2 places) */
    Examen ex_cap = ex1;
    ex_cap.id_module = id_analyse;
    ex_cap.id_salle  = id_petite;
    strcpy(ex_cap.heure_debut, "14:00");
    strcpy(ex_cap.heure_fin,   "16:00");
    ex_cap.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_cap, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Capacite depassee") != NULL);

    /* Conflit 2 : Salle deja occupee (Reseau isole dans Salle 1 meme horaire) */
    Examen ex_salle = ex1;
    ex_salle.id_module = id_reseaux;
    ex_salle.id_salle  = 1;
    ex_salle.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_salle, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Conflit salle") != NULL);

    /* Conflit 3 : Etudiant commun (Analyse partage 3 etudiants avec Algo) */
    Examen ex_etu = ex1;
    ex_etu.id_module = id_analyse;
    ex_etu.id_salle  = 2;
    ex_etu.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_etu, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Conflit etudiant") != NULL);

    /* Conflit 4 : Surveillant occupe (Reseau isole, Salle 2 libre, Surveillant 1 pris) */
    Examen ex_surv = ex1;
    ex_surv.id_module = id_reseaux;
    ex_surv.id_salle  = 2;
    ex_surv.ids_surveillants[0] = 1;
    assert(examen_verifier_conflits(db, &ex_surv, -1, rapport, sizeof(rapport)) > 0);
    assert(strstr(rapport, "Conflit surveillant") != NULL);

    /* Aucun conflit : Reseau isole, Salle 2, Surveillant 2 sur meme creneau -> OK */
    ex_surv.ids_surveillants[0] = 2;
    assert(examen_verifier_conflits(db, &ex_surv, -1, rapport, sizeof(rapport)) == 0);

    /* 5. Generation automatique pour les modules restants */
    printf("[3] Generation automatique...\n");
    int crees = examen_generer_automatique(db, "2027-06-15", 20, rapport, sizeof(rapport));
    printf("  %s\n", rapport);
    assert(crees > 0);

    /* 6. Filtres jour / semaine / mois & exports CSV / PDF */
    Examen *tous = examen_lister(db, PERIODE_TOUT, NULL);
    int n_ex = 0;
    for (Examen *c = tous; c != NULL; c = c->suivant) n_ex++;
    assert(n_ex == crees + 1);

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

    /* 7. Tests d'authentification (Admin, Etudiant CNE, Surveillant nom.prenom) */
    printf("[4] Tests d'authentification...\n");
    Utilisateur u;
    assert(auth_connecter(db, "admin", "mauvais", &u, err, sizeof(err)) == 0);
    assert(auth_connecter(db, "admin", "admin123", &u, err, sizeof(err)) == 1);
    assert(u.role == ROLE_ADMIN);
    assert(auth_connecter(db, "M9990001", "M9990001", &u, err, sizeof(err)) == 1);
    assert(u.role == ROLE_ETUDIANT && u.id_etudiant == id_etu);
    assert(auth_connecter(db, "idrissi.karim", "surv123", &u, err, sizeof(err)) == 1);
    assert(u.role == ROLE_SURVEILLANT && u.id_surveillant > 0);
    assert(etudiant_supprimer(db, id_etu) == 1);

    assert(auth_connecter(db, "admin", "admin123", &u, err, sizeof(err)) == 1);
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
