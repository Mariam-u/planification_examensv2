# Makefile — Planification des Examens ENSAH
# Compatible MinGW (Windows) et GCC (Linux)
# Usage : make        → build/app.exe
#         make tests  → compile chaque tests/*.c en build/<nom>.exe
#         make clean  → supprime build/

CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -Iinclude
SRCDIR  = src
BLDDIR  = build
TSTDIR  = tests

# --- Sources et objets -----------------------------------------------
SRCS  := $(wildcard $(SRCDIR)/*.c)
OBJS  := $(patsubst $(SRCDIR)/%.c,$(BLDDIR)/%.o,$(SRCS))
TARGET := $(BLDDIR)/app.exe

# Objets sans main.o (pour lier les tests sans double définition de main)
OBJS_NO_MAIN := $(filter-out $(BLDDIR)/main.o,$(OBJS))

# --- Règles principales ----------------------------------------------
.PHONY: all clean tests

all: $(BLDDIR) $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@
	@echo "==> Build OK : $@"

$(BLDDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# --- Création du répertoire build ------------------------------------
$(BLDDIR):
	mkdir -p $(BLDDIR)

# --- Compilation des tests -------------------------------------------
# Exemple : make tests/test_liste
tests/%: $(TSTDIR)/%.c $(OBJS_NO_MAIN) | $(BLDDIR)
	$(CC) $(CFLAGS) $^ -o $(BLDDIR)/$*.exe
	@echo "==> Test compilé : $(BLDDIR)/$*.exe"

# Compile tous les tests en une seule commande
tests: $(BLDDIR) $(OBJS_NO_MAIN)
	@for f in $(wildcard $(TSTDIR)/*.c); do \
	    name=$$(basename $$f .c); \
	    $(CC) $(CFLAGS) $$f $(OBJS_NO_MAIN) -o $(BLDDIR)/$$name.exe && \
	    echo "==> Test compilé : $(BLDDIR)/$$name.exe"; \
	done

# --- Nettoyage -------------------------------------------------------
clean:
	rm -rf $(BLDDIR)
	@echo "==> Dossier build/ supprimé."
