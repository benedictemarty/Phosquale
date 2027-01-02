# SPDX-License-Identifier: EUPL-1.2
# SQLDOS : système, commandes et disquette $(B)/systeme.imd. Appelé par le Makefile du projet (make dos).
CC ?= cc
OUTILS ?= ../tools
B ?= ../build/dos
CFLAGS ?= -O2 -Wall -Wextra
NOMS := CAT LIST COPY FORMAT DELETE RENAME BUILD APPEND SAVE PROT LINK JUMP DATE ASN VERIFY TTYSET VERSION RECUP NET
CMDS := $(NOMS:%=$(B)/%.CMD)
COMMUNS := equ.inc reseau.inc date.inc commun.inc nomme.inc remplace.inc filtres.inc voulu.inc
# fms à fms5 : les trous entre ces zones sont au pilote de N:, voir NET.SYS plus bas ; -Z refuse qu'on y déborde
ZONES := -z froid C200 C6FF -z variables CC50 CCBF -z noyau CD00 D3FF -z fms D400 D416 -z fms2 D435 D720 -z fms3 D754 DD87 -z fms4 DDA2 DDE5 -z fms5 DDFD DDFF -z disques DE00 DFFF -z effacer E280 E5FF -z tables CC00 CC4F -z imprimante CCC0 CCFF -Z
MINUS = $(shell echo $* | tr A-Z a-z)
DATE ?= $(shell date +%d/%m/%y)

$(B)/systeme.imd: $(B)/disque $(B)/SQLDOS.SYS $(B)/amorce.bin $(CMDS) $(B)/PRINT.SYS $(B)/NET.SYS erreurs.txt lisezmoi.txt
	$(B)/disque creer $@ -n SQLDOS -v 1 -d $(DATE)
	$(B)/disque ajouter $@ -b $(B)/SQLDOS.SYS SQLDOS.SYS
	$(B)/disque ajouter $@ -e erreurs.txt ERRORS.SYS
	for c in $(NOMS); do $(B)/disque ajouter $@ -b $(B)/$$c.CMD $$c.CMD || exit 1; done
	$(B)/disque ajouter $@ -b $(B)/PRINT.SYS PRINT.SYS
	$(B)/disque ajouter $@ -b $(B)/NET.SYS NET.SYS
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
# pilote de N: ; il emploie des adresses du système et loge dans ses places libres : SQLDOS.SYS et lui sont assemblés l'un contre l'autre
$(B)/places.inc: $(B)/SQLDOS.SYS
	awk '$$1 ~ /^(DLIT|DECR|DPIST0|DUNITE|DPRETE|UNITE|DENS|NSUITE|NHAUT)$$/ { printf "%-7s EQU $$%s\n", $$1, $$2 }' $(B)/dos.sym > $@
$(B)/NET.SYS: reseau.asm $(COMMUNS) $(B)/places.inc $(B)/asmram
	mkdir -p $(B)/reseau && cp *.inc $(B)/places.inc $(B)/reseau/ && sed 's|"construction/|"|' reseau.asm > $(B)/reseau/reseau.asm
	$(B)/asmram $(B)/reseau/reseau.asm $@ -l C74D -s $(B)/net.sym -z textes C700 C718 -z pilote C74D C83F -z d417 D417 D434 -z d721 D721 D753 -z dd88 DD88 DDA1 -z dde6 DDE6 DDFC -z dfe7 DFE7 DFFF -z d3xx $$(sed -n 's/^NSUITE *EQU .//p' $(B)/places.inc) D3E4 -z chaine CC42 CC4D -z haut E5C0 E5FF -Z
$(B)/amorce.bin: amorce.asm equ.inc $(B)/asmram
	$(B)/asmram amorce.asm $@ -r C100 C1FF -z amorce C100 C1FF
# les octets de l'amorçage, pour FORMAT
$(B)/amorce.inc: $(B)/amorce.bin
	od -An -v -tu1 -w16 $< | awk '{ printf "        FCB "; for (i = 1; i <= NF; i++) printf "%s%s", $$i, i < NF ? "," : "\n" }' > $@
$(B)/FORMAT.CMD: format.asm $(COMMUNS) $(B)/amorce.inc $(B)/asmram
	mkdir -p $(B)/format && cp *.inc $(B)/amorce.inc $(B)/format/ && sed 's|"construction/|"|' format.asm > $(B)/format/format.asm
	$(B)/asmram $(B)/format/format.asm $@ -l C100 -f C6FF -z FORMAT C100 C6FF
$(B)/NET.CMD: net.asm $(COMMUNS) $(B)/NET.SYS
	awk '$$1 ~ /^(HLIT|HECR|HPIST0|HUNITE)$$/ { printf "%-7s EQU $$%s\n", $$1, $$2 }' $(B)/net.sym > $(B)/reseau/entrees.inc
	cp $(COMMUNS) $(B)/reseau/ && sed 's|"construction/|"|' net.asm > $(B)/reseau/net.asm
	$(B)/asmram $(B)/reseau/net.asm $@ -l C100 -f C6FF -z NET C100 C6FF
.SECONDEXPANSION:
$(filter-out $(B)/FORMAT.CMD $(B)/NET.CMD,$(CMDS)): $(B)/%.CMD: $$(MINUS).asm $(COMMUNS) $(B)/asmram
	$(B)/asmram $(MINUS).asm $@ -l C100 -f C6FF -z $* C100 C6FF
