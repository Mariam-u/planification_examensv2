# Makefile — Application Desktop Planification des Examens (C99 + GTK4 + SQLite3)
CC      = gcc
PKG_CFG = pkg-config
CFLAGS  = -Wall -Wextra -std=c99 -Iinclude $(shell $(PKG_CFG) --cflags gtk4 sqlite3 cairo)
LIBS    = $(shell $(PKG_CFG) --libs gtk4 sqlite3 cairo) -mwindows

SRCDIR  = src
BLDDIR  = build
TARGET  = $(BLDDIR)/Planification_exam.Manar.Mariam.exe
SRCS    := $(wildcard $(SRCDIR)/*.c)

.PHONY: all clean test

all: $(BLDDIR) $(TARGET)

$(BLDDIR):
	mkdir -p $(BLDDIR)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $^ -o $@ $(LIBS)
	@echo "==> Build OK : $@"

test: $(BLDDIR)
	$(CC) -Wall -Wextra -std=c99 -Iinclude $(shell $(PKG_CFG) --cflags cairo sqlite3) \
	    tests/test_metier.c src/database.c src/filiere.c src/auth.c src/etudiant.c src/module.c src/salle.c src/surveillant.c src/examen.c \
	    -o $(BLDDIR)/test_metier.exe $(shell $(PKG_CFG) --libs cairo sqlite3)
	./$(BLDDIR)/test_metier.exe

clean:
	rm -rf $(BLDDIR)
