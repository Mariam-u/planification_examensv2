# PlanifExamens Pro — Application Desktop de Planification des Examens (C99 + GTK4 + SQLite)

Application Desktop native Windows écrite intégralement en **langage C (C99)** avec une interface **GTK4 (Modern Dashboard UI)** et une base de données relationnelle **SQLite3**.

---

## 1. Architecture du projet

```text
planification_examens_desktop/
├── include/
│   ├── structures.h     # Types métier (Etudiant, Module, Salle, Surveillant, Examen, DashboardStats)
│   ├── database.h       # Connexion SQLite, schéma relationnel, import data/*.txt
│   ├── etudiant.h       # CRUD SQLite étudiants, recherche CNE/nom, tri alphabétique
│   ├── module.h         # CRUD modules + gestion des inscriptions étudiantes
│   ├── salle.h          # CRUD salles, capacités, disponibilités et affectations
│   ├── surveillant.h    # CRUD surveillants + charge de surveillances
│   ├── examen.h         # Planification, détection des 4 conflits, génération auto, exports CSV/PDF
│   └── interface.h      # Interface graphique GTK4 (Modern Dashboard UI)
├── src/
│   ├── main.c
│   ├── database.c
│   ├── etudiant.c
│   ├── module.c
│   ├── salle.c
│   ├── surveillant.c
│   ├── examen.c
│   └── interface.c
├── tests/
│   └── test_metier.c    # Tests unitaires SQLite, conflits, génération auto et exports
├── data/                # Base SQLite (examens.db, créée automatiquement au lancement)
├── build/               # Exécutable compilé (examens_app.exe)
└── Makefile
```

---

## 2. Prérequis et installation (Windows — MSYS2 UCRT64)

1. Installer [MSYS2](https://www.msys2.org/) et ouvrir le terminal **MSYS2 UCRT64**.
2. Installer la chaîne GCC, GTK4, SQLite3 et `pkg-config` :
   ```bash
   pacman -Syu --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gtk4 mingw-w64-ucrt-x86_64-sqlite3 mingw-w64-ucrt-x86_64-pkgconf
   ```
3. Ajouter `C:\msys64\ucrt64\bin` à la variable système `PATH` de Windows (si ce n'est pas déjà fait) pour pouvoir lancer `Planification_exam.Manar.Mariam.exe` depuis PowerShell.

---

## 3. Compilation et exécution

### Depuis PowerShell
```powershell
cd "C:\Users\hp\.gemini\antigravity\scratch\planification_examens\desktop"
.\build\Planification_exam.Manar.Mariam.exe
```

Pour recompiler manuellement avec `gcc` :
```powershell
$cflags = (pkg-config --cflags gtk4 sqlite3) -split '\s+' | Where-Object { $_ -ne '' }
$libs   = (pkg-config --libs gtk4 sqlite3) -split '\s+' | Where-Object { $_ -ne '' }
gcc -Wall -Wextra -std=c99 -Iinclude @cflags src/*.c -o build/Planification_exam.Manar.Mariam.exe @libs -mwindows
```

### Lancer les tests métier (SQLite, détection des 4 conflits, exports)
```powershell
$cflags = (pkg-config --cflags cairo sqlite3) -split '\s+' | Where-Object { $_ -ne '' }
$libs   = (pkg-config --libs cairo sqlite3) -split '\s+' | Where-Object { $_ -ne '' }
gcc -Wall -Wextra -std=c99 -Iinclude @cflags tests/test_metier.c src/database.c src/etudiant.c src/module.c src/salle.c src/surveillant.c src/examen.c -o build/test_metier.exe @libs
.\build\test_metier.exe
```

---

## 4. Guide d'utilisation

1. **Tableau de bord** :
   - Affiche en temps réel le nombre total d'étudiants, modules, examens programmés, salles disponibles et examens à venir, ainsi que 2 graphiques Cairo dynamiques.
   - Le bouton **"Importer donnees ENSAH"** permet d'importer en un clic les données du projet console `../planification_examens/data/*.txt` dans `data/examens.db` (sans créer de doublons).
2. **Étudiants** : ajout, modification, suppression (cascade sur inscriptions), recherche instantanée par CNE ou nom, filtres par filière/niveau, tri alphabétique A→Z.
3. **Modules** : CRUD complet, filière/niveau/semestre/durée, et bouton **"Gerer les inscriptions..."** pour cocher les étudiants inscrits ou inscrire toute la promotion en 1 clic.
4. **Salles** : CRUD complet, capacité, statut disponible/indisponible, et consultation en direct des examens affectés à la salle sélectionnée.
5. **Surveillants** : CRUD complet avec suivi automatique du nombre de surveillances affectées.
6. **Planification** :
   - Création et modification d'examens (module, date via calendrier, créneau `HH:MM`, salle, jusqu'à 4 surveillants).
   - **Détection automatique des 4 conflits** avant validation : étudiant déjà convoqué, salle déjà occupée/indisponible, surveillant déjà affecté, capacité insuffisante.
   - Consultation filtrable **Tout / Par Jour / Par Semaine / Par Mois**.
7. **Planning & Export** :
   - Génération automatique sans conflit des modules restants.
   - Impression native Windows (`GtkPrintOperation`) et export **CSV** (UTF-8 BOM pour Excel) ou **PDF** vectoriel (`Cairo PDF`).
