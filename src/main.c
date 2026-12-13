/* main.c — Point d'entrée principal de l'application ENSAH.
 * 1. Charge toutes les données depuis data/ et construit les index (Hash + ABR).
 * 2. Lance la boucle du menu console.
 * 3. Sauvegarde automatiquement les données à la sortie.
 * 4. Libère toute la mémoire allouée. */
#include <stdio.h>
#include <string.h>
#include "structures.h"
#include "liste.h"
#include "enseignant.h"
#include "module.h"
#include "salle.h"
#include "creneau.h"
#include "fichier.h"
#include "hachage.h"
#include "arbre.h"
#include "menu.h"

int main(void) {
    AppData app;
    memset(&app, 0, sizeof(AppData));
    initialiserHash(&app.hash);

    /* 1. Chargement (étudiants et modules AVANT les inscriptions) */
    app.etudiants   = chargerEtudiants("data/etudiants.txt");
    app.enseignants = chargerEnseignants("data/enseignants.txt");
    app.modules     = chargerModules("data/modules.txt");
    app.salles      = chargerSalles("data/salles.txt", &app.nbSalles);
    app.creneaux    = chargerCreneaux("data/creneaux.txt", &app.nbCreneaux);
    chargerInscriptions("data/inscriptions.txt", app.modules, app.etudiants);

    /* Indexation O(1) par CNE et tri alphabétique par nom */
    for (Etudiant *e = app.etudiants; e != NULL; e = e->suivant) {
        insererHash(&app.hash, e);
        app.abr = insererABR(app.abr, e);
    }

    /* 2. Menu interactif */
    lancerMenu(&app);

    /* 3. Sauvegarde automatique */
    sauvegarderEtudiants("data/etudiants.txt", app.etudiants);
    sauvegarderEnseignants("data/enseignants.txt", app.enseignants);
    sauvegarderModules("data/modules.txt", app.modules);
    sauvegarderSalles("data/salles.txt", app.salles, app.nbSalles);
    sauvegarderCreneaux("data/creneaux.txt", app.creneaux, app.nbCreneaux);
    sauvegarderInscriptions("data/inscriptions.txt", app.modules);
    printf("Donnees sauvegardees dans data/.\n");

    /* 4. Libération complète de la mémoire */
    libererHash(&app.hash);
    libererABR(app.abr);
    libererEtudiants(app.etudiants);
    libererEnseignants(app.enseignants);
    libererModules(app.modules);
    libererSalles(app.salles);
    libererCreneaux(app.creneaux);

    return 0;
}
