# SPDX-License-Identifier: EUPL-1.2
# SQDOS : système, commandes et disquette $(B)/systeme.imd. Appelé par le Makefile du projet (make dos).
CC ?= cc
OUTILS ?= ../tools
B ?= ../build/dos
CFLAGS ?= -O2 -Wall -Wextra
NOMS := CAT LIST JUMP DATE ASN VERSION
CMDS := $(NOMS:%=$(B)/%.CMD)
ZONES := -z froid C200 C6FF -z variables CC50 CCBF -z noyau CD00 D3FF -z fms D400 DDFF -z disques DE00 DFFF
MINUS = $(shell echo $* | tr A-Z a-z)
DATE ?= $(shell date +%d/%m/%y)

$(B)/systeme.imd: $(B)/disque $(B)/SQDOS.SYS $(B)/amorce.bin $(CMDS) erreurs.txt lisezmoi.txt
	$(B)/disque creer $@ -n SQDOS -v 1 -d $(DATE)
	$(B)/disque ajouter $@ -b $(B)/SQDOS.SYS SQDOS.SYS
	$(B)/disque ajouter $@ -e erreurs.txt ERRORS.SYS
	for c in $(NOMS); do $(B)/disque ajouter $@ -b $(B)/$$c.CMD $$c.CMD || exit 1; done
	$(B)/disque ajouter $@ -t lisezmoi.txt LISEZMOI.TXT
	$(B)/disque amorce $@ $(B)/amorce.bin SQDOS.SYS
	$(B)/disque controler $@
$(B):
	mkdir -p $@
$(B)/asmram: $(OUTILS)/asmram.c $(OUTILS)/asm6809.c | $(B)
	$(CC) -std=c11 $(CFLAGS) -o $@ $<
$(B)/disque: $(OUTILS)/disque.c | $(B)
	$(CC) -std=c11 $(CFLAGS) -o $@ $<
$(B)/SQDOS.SYS: dos.asm $(wildcard *.inc) $(B)/asmram
	$(B)/asmram dos.asm $@ -l CD00 -L $(B)/dos.lst -s $(B)/dos.sym $(ZONES)
$(B)/amorce.bin: amorce.asm equ.inc $(B)/asmram
	$(B)/asmram amorce.asm $@ -r C100 C1FF -z amorce C100 C1FF
.SECONDEXPANSION:
$(CMDS): $(B)/%.CMD: $$(MINUS).asm equ.inc date.inc $(B)/asmram
	$(B)/asmram $(MINUS).asm $@ -l C100 -z $* C100 C6FF
