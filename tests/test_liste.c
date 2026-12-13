/* test_liste.c — Tests unitaires : CRUD étudiants/enseignants/salles/créneaux/modules,
 * copie indépendante dans inscrits, et suppression en cascade. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "structures.h"
#include "liste.h"
#include "enseignant.h"
#include "salle.h"
#include "creneau.h"
#include "module.h"

static void testCopieIndependanteEtSuppressionCascade(void) {
    printf("[test_liste] 1. Copie independante et suppression en cascade...\n");

    Etudiant *etudiants = NULL;
    etudiants = ajouterEtudiant(etudiants,
                    creerEtudiant(1, "R130001", "Alami",  "Sara",  "GINF", 1));
    etudiants = ajouterEtudiant(etudiants,
                    creerEtudiant(2, "R130002", "Benali", "Ahmed", "GINF", 1));
    etudiants = ajouterEtudiant(etudiants,
                    creerEtudiant(3, "R130003", "Tazi",   "Meryem","GINF", 1));

    Module *modules = NULL;
    modules = ajouterModule(modules, creerModule(1, "Algo",   "GINF", 1, 120, 1));
    modules = ajouterModule(modules, creerModule(2, "Prog C", "GINF", 1, 120, 2));

    Module   *m1 = rechercherModule(modules, 1);
    Module   *m2 = rechercherModule(modules, 2);
    Etudiant *e1 = rechercherEtudiant(etudiants, 1);
    Etudiant *e2 = rechercherEtudiant(etudiants, 2);
    Etudiant *e3 = rechercherEtudiant(etudiants, 3);

    inscrireEtudiant(m1, e1);
    inscrireEtudiant(m1, e2);
    inscrireEtudiant(m2, e1);
    inscrireEtudiant(m2, e3);

    assert(m1->nbInscrits == 2);
    assert(m2->nbInscrits == 2);
    /* Vérifier que la liste inscrits contient une COPIE, pas le pointeur original */
    assert(rechercherEtudiant(m1->inscrits, 1) != e1);
    assert(rechercherEtudiant(m2->inscrits, 1) != e1);

    /* Modifier l'original ne doit pas corrompre ni casser la copie */
    modifierEtudiant(etudiants, 1, "Alami-Modif", "Sara", "GINF", 2);
    assert(strcmp(e1->nom, "Alami-Modif") == 0);
    assert(strcmp(rechercherEtudiant(m1->inscrits, 1)->nom, "Alami") == 0);

    /* Supprimer l'étudiant 1 doit le retirer de m1 ET m2 */
    etudiants = supprimerEtudiant(etudiants, 1, modules);
    assert(rechercherEtudiant(etudiants, 1) == NULL);
    assert(m1->nbInscrits == 1);
    assert(m2->nbInscrits == 1);
    assert(rechercherEtudiant(m1->inscrits, 1) == NULL);
    assert(rechercherEtudiant(m2->inscrits, 1) == NULL);

    /* Suppression d'un ID inexistant : ne doit rien casser */
    etudiants = supprimerEtudiant(etudiants, 999, modules);
    assert(m1->nbInscrits == 1);
    assert(m2->nbInscrits == 1);

    /* Suppression d'un module */
    modules = supprimerModule(modules, 1);
    assert(rechercherModule(modules, 1) == NULL);
    assert(rechercherModule(modules, 2) != NULL);

    libererEtudiants(etudiants);
    libererModules(modules);
    printf("  -> OK\n");
}

static void testEnseignantsSallesCreneaux(void) {
    printf("[test_liste] 2. CRUD Enseignants, Salles, Creneaux...\n");

    /* Enseignants */
    Enseignant *ens = NULL;
    ens = ajouterEnseignant(ens, creerEnseignant(1, "Idrissi", "Karim"));
    ens = ajouterEnseignant(ens, creerEnseignant(2, "Benali",  "Fatima"));
    assert(genererIdEnseignant(ens) == 3);
    modifierEnseignant(ens, 2, "Benali2", "Fatima2");
    assert(strcmp(rechercherEnseignant(ens, 2)->nom, "Benali2") == 0);
    ens = supprimerEnseignant(ens, 1);
    assert(rechercherEnseignant(ens, 1) == NULL);
    libererEnseignants(ens);

    /* Salles */
    Salle *salles = NULL;
    int nbSalles = 0;
    salles = ajouterSalle(salles, &nbSalles, 1, "Amphi A", 120);
    salles = ajouterSalle(salles, &nbSalles, 2, "Salle B1", 40);
    assert(nbSalles == 2);
    assert(genererIdSalle(salles, nbSalles) == 3);
    modifierSalle(salles, nbSalles, 2, "Salle B1-Bis", 45);
    assert(rechercherSalle(salles, nbSalles, 2)->capacite == 45);
    salles = supprimerSalle(salles, &nbSalles, 1);
    assert(nbSalles == 1);
    assert(rechercherSalle(salles, nbSalles, 1) == NULL);
    salles = supprimerSalle(salles, &nbSalles, 2);
    assert(nbSalles == 0 && salles == NULL);
    libererSalles(salles);

    /* Créneaux */
    Creneau *creneaux = NULL;
    int nbCreneaux = 0;
    creneaux = ajouterCreneau(creneaux, &nbCreneaux, 1, "12/01/2027", "08:00", "10:00");
    creneaux = ajouterCreneau(creneaux, &nbCreneaux, 2, "12/01/2027", "10:30", "12:30");
    assert(nbCreneaux == 2);
    modifierCreneau(creneaux, nbCreneaux, 1, "15/01/2027", "09:00", "11:00");
    assert(strcmp(rechercherCreneau(creneaux, nbCreneaux, 1)->date, "15/01/2027") == 0);
    creneaux = supprimerCreneau(creneaux, &nbCreneaux, 2);
    assert(nbCreneaux == 1);
    libererCreneaux(creneaux);

    printf("  -> OK\n");
}

int main(void) {
    printf("=== TESTS UNITAIRES : test_liste ===\n");
    testCopieIndependanteEtSuppressionCascade();
    testEnseignantsSallesCreneaux();
    printf("=== Tous les tests test_liste ont REUSSI ===\n\n");
    return 0;
}
