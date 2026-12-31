# SPDX-License-Identifier: EUPL-1.2
# SQLDOS : système, commandes et disquette $(B)/systeme.imd. Appelé par le Makefile du projet (make dos).
CC ?= cc
OUTILS ?= ../tools
B ?= ../build/dos
CFLAGS ?= -O2 -Wall -Wextra
NOMS := CAT LIST COPY FORMAT DELETE RENAME BUILD APPEND SAVE PROT LINK JUMP DATE ASN VERIFY TTYSET VERSION RECUP
CMDS := $(NOMS:%=$(B)/%.CMD)
ZONES := -z froid C200 C6FF -z variables CC50 CCBF -z noyau CD00 D3FF -z fms D400 DDFF -z disques DE00 DFFF -z effacer E2C0 E5FF
MINUS = $(shell echo $* | tr A-Z a-z)
DATE ?= $(shell date +%d/%m/%y)

$(B)/systeme.imd: $(B)/disque $(B)/SQLDOS.SYS $(B)/amorce.bin $(CMDS) $(B)/PRINT.SYS erreurs.txt lisezmoi.txt
	$(B)/disque creer $@ -n SQLDOS -v 1 -d $(DATE)
	$(B)/disque ajouter $@ -b $(B)/SQLDOS.SYS SQLDOS.SYS
	$(B)/disque ajouter $@ -e erreurs.txt ERRORS.SYS
	for c in $(NOMS); do $(B)/disque ajouter $@ -b $(B)/$$c.CMD $$c.CMD || exit 1; done
	$(B)/disque ajouter $@ -b $(B)/PRINT.SYS PRINT.SYS
	$(B)/disque ajouter $@ -t lisezmoi.txt LISEZMOI.TXT
	$(B)/disque amorce $@ $(B)/amorce.bin SQLDOS.SYS
	$(B)/disque controler $@
$(B):
	mkdir -p $@
$(B)/asmram: $(OUTILS)/asmram.c $(OUTILS)/asm6809.c | $(B)
	$(CC) -std=c11 $(CFLAGS) -o $@ $<
$(B)/disque: $(OUTILS)/disque.c | $(B)
	$(CC) -std=c11 $(CFLAGS) -o $@ $<
$(B)/SQLDOS.SYS: dos.asm $(wildcard *.inc) $(B)/asmram
	$(B)/asmram dos.asm $@ -l CD00 -L $(B)/dos.lst -s $(B)/dos.sym $(ZONES)
$(B)/PRINT.SYS: print.asm equ.inc $(B)/asmram
	$(B)/asmram print.asm $@ -l CCC0 -z initialiser CCC0 CCD7 -z prete CCD8 CCE3 -z envoyer CCE4 CCF7
$(B)/amorce.bin: amorce.asm equ.inc $(B)/asmram
	$(B)/asmram amorce.asm $@ -r C100 C1FF -z amorce C100 C1FF
# les octets de l'amorçage, pour FORMAT
$(B)/amorce.inc: $(B)/amorce.bin
	od -An -v -tu1 -w16 $< | awk '{ printf "        FCB "; for (i = 1; i <= NF; i++) printf "%s%s", $$i, i < NF ? "," : "\n" }' > $@
COMMUNS := equ.inc date.inc commun.inc nomme.inc remplace.inc filtres.inc voulu.inc
$(B)/FORMAT.CMD: format.asm $(COMMUNS) $(B)/amorce.inc $(B)/asmram
	mkdir -p $(B)/format && cp *.inc $(B)/amorce.inc $(B)/format/ && sed 's|"construction/|"|' format.asm > $(B)/format/format.asm
	$(B)/asmram $(B)/format/format.asm $@ -l C100 -f C6FF -z FORMAT C100 C6FF
.SECONDEXPANSION:
$(filter-out $(B)/FORMAT.CMD,$(CMDS)): $(B)/%.CMD: $$(MINUS).asm $(COMMUNS) $(B)/asmram
	$(B)/asmram $(MINUS).asm $@ -l C100 -f C6FF -z $* C100 C6FF
