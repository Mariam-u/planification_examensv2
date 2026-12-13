/* test_structures.c — Tests unitaires : Table de hachage (CNE, collisions)
 * et Arbre Binaire de Recherche (ABR, tri par nom, suppression). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "structures.h"
#include "liste.h"
#include "hachage.h"
#include "arbre.h"

static void testTableHachage(void) {
    printf("[test_structures] 1. Table de hachage et collisions...\n");

    /* Deux CNE ayant exactement la même somme ASCII → collision volontaire */
    const char *cne1 = "R130012";
    const char *cne2 = "R130021";
    assert(hacher(cne1, TAILLE_HASH) == hacher(cne2, TAILLE_HASH));

    TableHash hash;
    initialiserHash(&hash);

    Etudiant *e1 = creerEtudiant(1, cne1, "Alami",  "Sara",  "GINF", 1);
    Etudiant *e2 = creerEtudiant(2, cne2, "Benali", "Ahmed", "GINF", 1);
    Etudiant *e3 = creerEtudiant(3, "R999999", "Tazi", "Omar", "GINF", 2);

    Etudiant *liste = NULL;
    liste = ajouterEtudiant(liste, e1);
    liste = ajouterEtudiant(liste, e2);
    liste = ajouterEtudiant(liste, e3);

    insererHash(&hash, e1);
    insererHash(&hash, e2);
    insererHash(&hash, e3);

    /* Recherche O(1) même en cas de collision */
    assert(rechercherParCNE(&hash, cne1) == e1);
    assert(rechercherParCNE(&hash, cne2) == e2);
    assert(rechercherParCNE(&hash, "R999999") == e3);
    assert(rechercherParCNE(&hash, "INCONNU") == NULL);

    /* Suppression d'un maillon en collision : l'autre reste accessible */
    supprimerHash(&hash, cne1);
    assert(rechercherParCNE(&hash, cne1) == NULL);
    assert(rechercherParCNE(&hash, cne2) == e2);

    libererHash(&hash);
    libererEtudiants(liste);
    printf("  -> OK\n");
}

static void testABR(void) {
    printf("[test_structures] 2. ABR (insertion, recherche, suppression)...\n");

    Etudiant *e1 = creerEtudiant(1, "C1", "Idrissi",  "Karim", "GINF", 1);
    Etudiant *e2 = creerEtudiant(2, "C2", "Alami",    "Sara",  "GINF", 1);
    Etudiant *e3 = creerEtudiant(3, "C3", "Tazi",     "Meryem","GINF", 1);
    Etudiant *e4 = creerEtudiant(4, "C4", "Benali",   "Ahmed", "GINF", 1);
    Etudiant *e5 = creerEtudiant(5, "C5", "Cherkaoui","Nadia", "GINF", 2);

    Etudiant *liste = NULL;
    liste = ajouterEtudiant(liste, e1);
    liste = ajouterEtudiant(liste, e2);
    liste = ajouterEtudiant(liste, e3);
    liste = ajouterEtudiant(liste, e4);
    liste = ajouterEtudiant(liste, e5);

    NoeudABR *abr = NULL;
    for (Etudiant *c = liste; c != NULL; c = c->suivant) {
        abr = insererABR(abr, c);
    }

    assert(rechercherABR(abr, "Idrissi")   == e1);
    assert(rechercherABR(abr, "Alami")     == e2);
    assert(rechercherABR(abr, "Tazi")      == e3);
    assert(rechercherABR(abr, "Benali")    == e4);
    assert(rechercherABR(abr, "Cherkaoui") == e5);
    assert(rechercherABR(abr, "Zzzzz")     == NULL);

    /* Suppression racine / nœud à 2 enfants */
    abr = supprimerABR(abr, 1);
    assert(rechercherABR(abr, "Idrissi") == NULL);
    assert(rechercherABR(abr, "Alami")   == e2);
    assert(rechercherABR(abr, "Tazi")    == e3);

    /* Suppression feuille */
    abr = supprimerABR(abr, 4);
    assert(rechercherABR(abr, "Benali") == NULL);
    assert(rechercherABR(abr, "Cherkaoui") == e5);

    libererABR(abr);
    libererEtudiants(liste);
    printf("  -> OK\n");
}

int main(void) {
    printf("=== TESTS UNITAIRES : test_structures ===\n");
    testTableHachage();
    testABR();
    printf("=== Tous les tests test_structures ont REUSSI ===\n\n");
    return 0;
}
