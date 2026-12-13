# Rapport Explicatif Complet — Projet Planification des Examens (ENSAH)

Ce document explique **comment tout le projet a été conçu, structuré et codé en C**, étape par étape, pour que tu puisses le comprendre parfaitement et le présenter facilement lors de ta soutenance.

---

## 1. Vue d'ensemble : les 2 versions dans ton espace de travail

Tu disposes de **deux dossiers complémentaires** :

1. **`planification_examens/` (Version Console C99 — Partie A ENSAH)**
   - C'est ton projet initial à deux avec **Manar** (déjà présent sur GitHub `Mariam-u/planification_examensv2.git`, commit `3a3e86f`).
   - Persistance en fichiers texte (`data/*.txt`, séparateur `;`), listes chaînées (`liste.c`, `module.c`, `enseignant.c`), tableaux dynamiques (`salle.c`, `creneau.c`), table de hachage `101` (`hachage.c`), ABR (`arbre.c`), menu console (`menu.c`) et stubs pour Manar (`stubs_manar.c`).

2. **`planification_examens_desktop/` (Version Desktop GTK4 + SQLite3 — `PlanifExamens Pro`)**
   - C'est la **véritable application graphique native Windows (`.exe`)** en langage **C99**, avec interface **Modern Dashboard UI (GTK4)**, base de données permanente **SQLite3**, gestion des **7 filières ENSAH**, détection automatique des conflits et génération d'emplois du temps en **PDF / CSV / Impression**.

---

## 2. Comment l'application Desktop fonctionne de l'intérieur

Pour garder un code propre et professionnel (comme un vrai logiciel), le programme est découpé en **3 couches indépendantes** :

```text
┌─────────────────────────────────────────────────────────────┐
│  1. INTERFACE GRAPHIQUE (interface.c / interface.h)         │
│     GTK4 + CSS + Cairo (graphiques) + GtkPrintOperation     │
└──────────────────────────┬──────────────────────────────────┘
                           │ appelle les fonctions C
┌──────────────────────────▼──────────────────────────────────┐
│  2. LOGIQUE MÉTIER (filiere.c, etudiant.c, module.c,        │
│                     salle.c, surveillant.c, examen.c)       │
│     Règles métier, validation, détection des 4 conflits,    │
│     génération automatique, exports CSV & PDF               │
└──────────────────────────┬──────────────────────────────────┘
                           │ requêtes SQL paramétrées
┌──────────────────────────▼──────────────────────────────────┐
│  3. BASE DE DONNÉES (database.c / SQLite3)                  │
│     Fichier permanent : data/examens.db                     │
└─────────────────────────────────────────────────────────────┘
```

### Rôle exact de chaque fichier

| Fichier | Ce qu'il fait concrètement |
|---|---|
| `src/main.c` | Point d'entrée : ouvre `data/examens.db` via `db_ouvrir()`, crée la fenêtre `GtkApplication`, lance la boucle graphique puis ferme proprement SQLite et libère la mémoire à la fermeture. |
| `src/database.c` | Crée les 8 tables SQLite (`filieres`, `etudiants`, `modules`, `inscriptions`, `salles`, `surveillants`, `examens`, `examen_surveillants`), active les clés étrangères (`PRAGMA foreign_keys = ON`), calcule les compteurs du Tableau de bord (`db_obtenir_stats`) et permet l'import depuis `data/*.txt`. |
| `src/filiere.c` | Gère les **7 filières du cycle ingénieur ENSAH** (`GI`, `ID`, `TDIA`, `GC`, `GEER`, `GEE`, `GM`). À l'initialisation, crée automatiquement pour **chaque filière** sa propre liste d'étudiants (`5` étudiants initiaux par filière, marqués `est_fictif = 1`) et ses **4 modules dédiés** (`28` modules au total) en inscrivant automatiquement les étudiants de chaque promotion. Permet aussi de supprimer les données fictives ou d'importer un fichier CSV/TXT de vrais étudiants. |
| `src/etudiant.c` | Gère le CRUD (`etudiant_ajouter`, `etudiant_modifier`, `etudiant_supprimer`, `etudiant_lister`), empêche les doublons de numéro étudiant (`LOWER(cne)`), filtre par recherche/filière/niveau et trie alphabétiquement (`ORDER BY nom COLLATE NOCASE`). |
| `src/module.c` | Gère le CRUD des modules et la table de liaison `inscriptions` (`module_inscrire_etudiant`, `module_desinscrire_etudiant`, `module_inscrire_promotion`). |
| `src/salle.c` | Gère les salles (nom unique, capacité, disponibilité) et empêche la suppression d'une salle déjà utilisée par un examen (`ON DELETE RESTRICT`). |
| `src/surveillant.c` | Gère les surveillants et calcule automatiquement leur nombre de surveillances affectées. |
| `src/examen.c` | Contient le **cœur algorithmique** : validation date/heure, **détection des 4 types de conflits**, filtres Jour/Semaine/Mois, **génération automatique sans conflit**, export **CSV** (UTF-8 avec BOM pour Excel) et export **PDF vectoriel** en grille Emploi du Temps (`cairo-pdf.h`). |
| `src/interface.c` | Construit toute l'interface GTK4 : le thème CSS (bleu nuit `#0F172A`, blanc `#FFFFFF`, bleu clair `#38BDF8`), la barre latérale à 8 onglets, les 2 graphiques **Cairo** du Tableau de bord, les tableaux interactifs, la fenêtre modale d'inscriptions, le calendrier et les **grilles Emploi du Temps séparées par filière**. |

---

## 3. Comment fonctionnent les mécanismes importants (à expliquer en soutenance)

### A. Pourquoi la structure `AppUI` et aucun global ?
Dans `include/interface.h`, la structure `AppUI` regroupe le pointeur vers la base (`sqlite3 *db`) et les pointeurs vers tous les widgets GTK4 (`GtkWidget *`). Elle est allouée dans `main.c` et transmise aux callbacks via `g_signal_connect`. À chaque ajout, modification ou suppression, l'interface appelle `interface_rafraichir_tout(ui)` pour recalculer immédiatement tous les tableaux, compteurs KPI et graphiques depuis SQLite.

### B. Comment sont détectés les 4 conflits (`examen_verifier_conflits`)
Deux examens à la même `date_exam` se chevauchent si et seulement si :
$$\text{heure\_debut}_1 < \text{heure\_fin}_2 \quad \text{ET} \quad \text{heure\_fin}_1 > \text{heure\_debut}_2$$

Avant d'enregistrer ou modifier un examen, `examen_verifier_conflits()` exécute 4 vérifications SQLite :
1. **Disponibilité & Capacité de salle** : vérifie que `disponible == 1` et que `nb_inscrits(module) <= capacite(salle)`.
2. **Conflit de salle** : vérifie qu'aucun autre examen (`id != ignorer_id`) n'occupe déjà `id_salle` sur un créneau qui chevauche.
3. **Conflit d'étudiants** : joint `inscriptions` sur `id_etudiant` pour détecter si au moins un étudiant du module a déjà un autre examen au même moment (et affiche les noms/CNE en conflit).
4. **Conflit de surveillants** : vérifie dans `examen_surveillants` qu'aucun des surveillants cochés ne surveille déjà un autre examen sur ce créneau.

Si au moins 1 conflit est détecté, l'enregistrement est **bloqué** et le détail exact s'affiche dans la bannière rouge et une fenêtre d'alerte.

### C. Comment fonctionne la génération automatique (`examen_generer_automatique`)
1. Récupère tous les modules qui n'ont pas encore d'examen, triés par **nombre d'inscrits décroissant** (on place les plus contraints en premier, comme dans l'heuristique Welsh-Powell).
2. Parcourt les jours à partir de `date_debut` et les 3 créneaux journaliers (`08:30-10:30`, `11:00-13:00`, `14:30-16:30`).
3. Choisit la **plus petite salle disponible** capable d'accueillir l'effectif sans conflit étudiant ni conflit salle (`best-fit`).
4. Associe jusqu'à `2` surveillants libres (en vérifiant qu'aucun conflit surveillant n'apparaît).

### D. Comment fonctionnent les graphiques, l'impression et le PDF (`Cairo`)
- **Graphiques du Dashboard** : `GtkDrawingArea` appelle `dessiner_graph_dates()` et `dessiner_graph_modules()`, qui interrogent SQLite et dessinent des barres proportionnelles aux vraies données en base.
- **Emploi du temps visuel** : `remplir_emploi_du_temps()` crée un bloc séparé pour chacune des **7 filières**, avec une grille `GtkGrid` (`Créneaux` en lignes × `Dates` en colonnes) et des cartes cliquables colorées par filière.
- **Export PDF (`examen_exporter_pdf`)** : crée une surface vectorielle `cairo_pdf_surface_create()` en format **A4 paysage (`842 × 595 pt`)** et dessine un tableau Emploi du Temps par filière, avec pagination automatique.
- **Impression (`GtkPrintOperation`)** : ouvre le dialogue d'impression natif de Windows et dessine chaque page via Cairo.

---

## 4. Comment tout cela a été compilé sur Windows

Dans ton environnement **MSYS2 UCRT64** (`gcc 16.2.0`), `pkg-config` fournit automatiquement les chemins d'en-têtes (`-I`) et les bibliothèques (`-l`) pour **GTK4**, **Cairo** et **SQLite3** :

```powershell
$cflags = (pkg-config --cflags gtk4 sqlite3) -split '\s+' | Where-Object { $_ -ne '' }
$libs   = (pkg-config --libs gtk4 sqlite3) -split '\s+' | Where-Object { $_ -ne '' }
gcc -Wall -Wextra -std=c99 -Iinclude @cflags src/*.c -o build/PlanifExamensPro_Final.exe @libs -mwindows
```

- `-Wall -Wextra -std=c99` : compilation stricte en C99 avec **0 warning**.
- `-mwindows` : génère une vraie application Desktop Windows (sans console noire derrière la fenêtre).
- `tests/test_metier.c` : programme de test automatisé qui vérifie l'ouverture SQLite, les 7 filières, les 4 conflits, la génération auto et les exports CSV/PDF (`test_metier.exe` → `exit=0`).
