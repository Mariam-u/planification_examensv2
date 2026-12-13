# Application de Planification des Examens — ENSAH

Application console écrite en **C99** permettant de gérer les étudiants, enseignants, modules, salles et créneaux d'examens, avec persistance dans des fichiers texte (`data/`, séparateur `;`) et génération automatique d'un planning sans conflit.

---

## Architecture et répartition

- **Partie A — Mariam** *(structures de données, persistance, interface console)*
  - Entités : `Etudiant` ([liste.h](include/liste.h) / [liste.c](src/liste.c)), `Enseignant`, `Module`, `Salle`, `Creneau`
  - Structures d'indexation : Table de hachage par CNE (`TAILLE_HASH = 101`, chaînage) et Arbre Binaire de Recherche trié par nom ([hachage.h](include/hachage.h), [arbre.h](include/arbre.h))
  - Persistance : chargement/sauvegarde de tous les fichiers `data/*.txt` ([fichier.h](include/fichier.h))
  - Interface console sécurisée ([menu.c](src/menu.c), [utils.c](src/utils.c))
- **Partie B — Manar** *(cœur algorithmique — en cours d'intégration via [planning.h](include/planning.h))*
  - Graphe de conflits, coloration Welsh-Powell, affectation des salles et surveillants, export du planning
  - Actuellement représentée par les stubs temporaires dans [src/stubs_manar.c](src/stubs_manar.c)

### Arborescence
```
planification_examens/
├── include/          # En-têtes (.h) dont structures.h (contrat figé)
├── src/              # Implémentations (.c) + main.c + stubs_manar.c
├── data/             # Fichiers texte de persistance (jeu de test inclus)
├── output/           # Dossier des exports de planning
├── tests/            # Tests unitaires (test_liste, test_fichier, test_structures)
├── docs/             # Documentation
├── build/            # Binaire généré (ignoré par Git)
├── Makefile
└── README.md
```

---

## Formats des fichiers (`data/`, séparateur `;`)

| Fichier | Format | Exemple |
|---|---|---|
| `etudiants.txt` | `id;cne;nom;prenom;filiere;niveau` | `1;R130012301;Alami;Sara;GINF;1` |
| `enseignants.txt` | `id;nom;prenom` | `1;Idrissi;Karim` |
| `modules.txt` | `id;nom;filiere;semestre;duree;idEnseignant` | `1;Algorithmique;GINF;1;120;1` |
| `salles.txt` | `id;nom;capacite` | `1;Amphi A;120` |
| `creneaux.txt` | `id;date;heureDebut;heureFin` | `1;12/01/2027;08:00;10:00` |
| `inscriptions.txt` | `idEtudiant;idModule` | `1;1` |

> **Remarque** : `etudiants.txt` et `modules.txt` sont toujours chargés avant `inscriptions.txt`. Les lignes vides ou mal formées sont ignorées avec un avertissement sur `stderr`.

---

## Compilation et exécution

### Avec `gcc` directement (Windows MinGW ou Linux)
```bash
mkdir -p build
gcc -Wall -Wextra -std=c99 -Iinclude src/*.c -o build/app.exe
./build/app.exe
```

### Avec `make`
```bash
make         # compile build/app.exe
make tests   # compile tous les tests unitaires dans build/
make clean   # supprime build/
```

---

## Utilisation

Au lancement, `app.exe` charge automatiquement `data/*.txt`, construit la table de hachage (recherche O(1) par CNE) et l'ABR (affichage trié par nom), puis ouvre le menu :

1. **Gérer les étudiants** : ajout, affichage, tri alphabétique (ABR), recherche CNE (Hash), recherche nom (ABR), modification, suppression en cascade, inscription à un module
2. **Gérer les enseignants** : CRUD complet
3. **Gérer les modules** : CRUD complet, consultation des inscrits, inscription/désinscription
4. **Gérer les salles et créneaux** : CRUD sur tableaux dynamiques (`malloc`/`realloc`)
5. **Gérer / Consulter / Exporter le planning** : options 5, 6, 7 reliées à la Partie B
0. **Quitter** : sauvegarde automatique dans `data/` et libération complète de la mémoire

---

## Tests unitaires (Partie A)

```bash
gcc -Wall -Wextra -std=c99 -Iinclude tests/test_liste.c src/utils.c src/liste.c src/enseignant.c src/salle.c src/creneau.c src/module.c src/fichier.c src/hachage.c src/arbre.c -o build/test_liste.exe
gcc -Wall -Wextra -std=c99 -Iinclude tests/test_fichier.c src/utils.c src/liste.c src/enseignant.c src/salle.c src/creneau.c src/module.c src/fichier.c src/hachage.c src/arbre.c -o build/test_fichier.exe
gcc -Wall -Wextra -std=c99 -Iinclude tests/test_structures.c src/utils.c src/liste.c src/enseignant.c src/salle.c src/creneau.c src/module.c src/fichier.c src/hachage.c src/arbre.c -o build/test_structures.exe
```

Couverture :
- `test_liste` : copies indépendantes dans `Module.inscrits`, suppression d'un étudiant en cascade sur tous les modules, CRUD complet
- `test_fichier` : fichier absent sans plantage, lignes vides/mal formées ignorées, sauvegarde puis rechargement à l'identique
- `test_structures` : collisions dans la table de hachage (`TAILLE_HASH = 101`), recherche O(1) par CNE, insertion/recherche/suppression ABR

---

## Auteurs
- **Mariam** — Partie A (ENSAH)
- **Manar** — Partie B (ENSAH)
