/* test_fichier.c — Tests unitaires des cas limites de persistence :
 * - fichier absent (message clair, NULL / nb=0, pas de plantage)
 * - lignes vides et mal formées (ignorées avec avertissement)
 * - sauvegarde puis rechargement (données identiques) */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "structures.h"
#include "liste.h"
#include "enseignant.h"
#include "salle.h"
#include "creneau.h"
#include "module.h"
#include "fichier.h"

static void testFichierAbsent(void) {
    printf("[test_fichier] 1. Fichier absent sans plantage...\n");

    int nbSalles   = 99;
    int nbCreneaux = 99;
    assert(chargerEtudiants("data/inexistant_xyz.txt")   == NULL);
    assert(chargerEnseignants("data/inexistant_xyz.txt") == NULL);
    assert(chargerModules("data/inexistant_xyz.txt")     == NULL);
    assert(chargerSalles("data/inexistant_xyz.txt", &nbSalles)     == NULL);
    assert(nbSalles == 0);
    assert(chargerCreneaux("data/inexistant_xyz.txt", &nbCreneaux) == NULL);
    assert(nbCreneaux == 0);
    chargerInscriptions("data/inexistant_xyz.txt", NULL, NULL);

    printf("  -> OK\n");
}

static void testLignesMalFormees(void) {
    printf("[test_fichier] 2. Lignes vides et mal formees ignorees...\n");

    const char *fEtu = "output/tmp_malforme_etu.txt";
    FILE *f = fopen(fEtu, "w");
    assert(f != NULL);
    fprintf(f, "\n");                                  /* ligne vide */
    fprintf(f, "ligne_sans_separateur\n");             /* mal formée */
    fprintf(f, "abc;R1300;Alami;Sara;GINF;1\n");       /* id non numérique */
    fprintf(f, "1;;Alami;Sara;GINF;1\n");              /* champ CNE vide */
    fprintf(f, "1;R13001;Alami;Sara;GINF;1;EXTRA\n");  /* trop de champs */
    fprintf(f, "10;R13010;Alami;Sara;GINF;1\n");       /* VALIDE */
    fprintf(f, "20;R13020;Benali;Omar;GINF;2\n");      /* VALIDE */
    fclose(f);

    Etudiant *liste = chargerEtudiants(fEtu);
    assert(liste != NULL);
    assert(rechercherEtudiant(liste, 10) != NULL);
    assert(rechercherEtudiant(liste, 20) != NULL);
    assert(liste->suivant != NULL && liste->suivant->suivant == NULL);

    libererEtudiants(liste);
    remove(fEtu);
    printf("  -> OK\n");
}

static void testSauvegardeEtRechargement(void) {
    printf("[test_fichier] 3. Sauvegarde puis rechargement identique...\n");

    Etudiant   *etudiants   = chargerEtudiants("data/etudiants.txt");
    Enseignant *enseignants = chargerEnseignants("data/enseignants.txt");
    Module     *modules     = chargerModules("data/modules.txt");
    int nbSalles = 0, nbCreneaux = 0;
    Salle   *salles   = chargerSalles("data/salles.txt", &nbSalles);
    Creneau *creneaux = chargerCreneaux("data/creneaux.txt", &nbCreneaux);
    chargerInscriptions("data/inscriptions.txt", modules, etudiants);

    const char *tmpEtu = "output/tmp_etu.txt";
    const char *tmpEns = "output/tmp_ens.txt";
    const char *tmpMod = "output/tmp_mod.txt";
    const char *tmpSal = "output/tmp_sal.txt";
    const char *tmpCre = "output/tmp_cre.txt";
    const char *tmpIns = "output/tmp_ins.txt";

    sauvegarderEtudiants(tmpEtu, etudiants);
    sauvegarderEnseignants(tmpEns, enseignants);
    sauvegarderModules(tmpMod, modules);
    sauvegarderSalles(tmpSal, salles, nbSalles);
    sauvegarderCreneaux(tmpCre, creneaux, nbCreneaux);
    sauvegarderInscriptions(tmpIns, modules);

    Etudiant   *reEtu = chargerEtudiants(tmpEtu);
    Enseignant *reEns = chargerEnseignants(tmpEns);
    Module     *reMod = chargerModules(tmpMod);
    int reNbSal = 0, reNbCre = 0;
    Salle   *reSal = chargerSalles(tmpSal, &reNbSal);
    Creneau *reCre = chargerCreneaux(tmpCre, &reNbCre);
    chargerInscriptions(tmpIns, reMod, reEtu);

    assert(reNbSal == nbSalles);
    assert(reNbCre == nbCreneaux);

    for (Etudiant *e = etudiants; e != NULL; e = e->suivant) {
        Etudiant *r = rechercherEtudiant(reEtu, e->id);
        assert(r != NULL);
        assert(strcmp(r->cne, e->cne) == 0);
        assert(strcmp(r->nom, e->nom) == 0);
        assert(r->niveau == e->niveau);
    }

    for (Module *m = modules; m != NULL; m = m->suivant) {
        Module *rm = rechercherModule(reMod, m->id);
        assert(rm != NULL);
        assert(rm->nbInscrits == m->nbInscrits);
        assert(strcmp(rm->nom, m->nom) == 0);
    }

    for (Enseignant *e = enseignants; e != NULL; e = e->suivant) {
        Enseignant *re = rechercherEnseignant(reEns, e->id);
        assert(re != NULL && strcmp(re->nom, e->nom) == 0);
    }

    libererEtudiants(reEtu);
    libererEnseignants(reEns);
    libererModules(reMod);
    libererSalles(reSal);
    libererCreneaux(reCre);

    libererEtudiants(etudiants);
    libererEnseignants(enseignants);
    libererModules(modules);
    libererSalles(salles);
    libererCreneaux(creneaux);

    remove(tmpEtu); remove(tmpEns); remove(tmpMod);
    remove(tmpSal); remove(tmpCre); remove(tmpIns);
    printf("  -> OK\n");
}

int main(void) {
    printf("=== TESTS UNITAIRES : test_fichier ===\n");
    testFichierAbsent();
    testLignesMalFormees();
    testSauvegardeEtRechargement();
    printf("=== Tous les tests test_fichier ont REUSSI ===\n\n");
    return 0;
}
