# SPDX-License-Identifier: EUPL-1.2
# make | make SDL2=0 | make tests | make SANITIZE=1 tests | make run CART=jeu.rom | make run TAPE=jeu.wav
CC ?= cc
SDL2 ?= 1
B := build/sdl$(SDL2)$(if $(SANITIZE),-san)
CFLAGS ?= -O2 -g
override CFLAGS += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Wpedantic -Iinclude -Isrc/io/nano -MMD -MP
ifdef SANITIZE
override CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
LDFLAGS += -fsanitize=address,undefined
endif
CORE := src/systeme.c src/machine.c src/bootrom.c src/cpu/m6809.c src/video/ef9365.c src/audio/ay8910.c src/io/pia6821.c src/io/keyboard.c src/io/acia6850.c src/storage/tape.c src/storage/disk.c src/storage/state.c src/io/net.c src/io/telecharge.c src/io/modem.c src/io/wifi.c src/io/picowifi/pont.c src/io/picowifi/at_modem.c src/io/nano/hdlc.c src/io/nano/mc6854.c src/io/nano/bus.c src/io/nano/nrp.c src/io/nano/tete.c src/io/nano/busnet.c src/io/nano/nano.c src/io/printer.c src/io/png.c src/io/wd1770.c src/debug/disasm.c src/debug/debug.c src/config.c src/ui/menu.c build/moniteur.c build/charset.c
APP := src/main.c
ifeq ($(SDL2),1)
APP += src/frontend_sdl.c src/pads_sdl.c
PADS := test_pads
SDLF := $(shell pkg-config --cflags sdl2) -DHAVE_SDL2
SDLL := $(shell pkg-config --libs sdl2)
endif
COREO := $(CORE:%.c=$(B)/%.o)
APPO := $(APP:%.c=$(B)/%.o)
TESTS := test_m6809 test_ef9365 test_tape test_disk test_machine test_monitor test_debug test_menu test_state test_printer test_pen test_modem test_wifi test_nano test_nanonet test_nanocart test_editeur test_telecharge test_rom_libre

.PHONY: serveur test-serveur test-prophet dist-n web run-web test-web dist-atelier dist-dynastar dynastar test-dynastar exemple exemples nouveau exemple-cassette cassette essai-cassette lire-cassette test_cassette test_exemples test_pads all run demo jeu invasion invasion-cassette invasion-disquette invader invader-cassette invader-disquette supports test_invasion dos sqldos sqdos travail test_sqldos test-sqldos-long test-sqldos-origine contre-dos dist dist-squale dist-windows windows test-windows tests test-cli test-rom test-libre comparaison clean FORCE $(TESTS)
all: phosquale cartouches/terminal.rom cartouches/invasion.rom cartouches/serveur.rom cartouches/editeur.rom cartouches/nanopost.rom supports
phosquale: $(B)/phosquale FORCE
	@cmp -s $< $@ || install -m 755 $< $@
$(B)/phosquale: $(COREO) $(APPO)
	$(CC) $(LDFLAGS) -o $@ $^ $(SDLL) -lm -lpthread
$(B)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(if $(filter $(APP),$<),$(SDLF)) -c -o $@ $<
$(B)/test_%: $(B)/tests/test_%.o $(COREO)
	$(CC) $(LDFLAGS) -o $@ $^ -lm -lpthread
# moniteur libre : assemblé, puis mis dans le programme sous forme de tableau C
build/asm6809: tools/asm6809.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
rom/moniteur.bin: rom/moniteur.asm $(wildcard rom/*.inc) build/asm6809
	build/asm6809 rom/moniteur.asm $@ build/moniteur.lst
build/moniteur.c: rom/moniteur.bin
	{ echo '#include "squale.h"'; echo 'const uint8_t open_rom[0x2000] = {'; od -An -v -tx1 $< | sed 's/\([0-9a-f][0-9a-f]\)/0x\1,/g'; echo '};'; } > $@
# caractères libres de l'EF9365, 480 octets, eux aussi mis dans le programme
build/caracteres: tools/caracteres.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
rom/charset_libre.rom: rom/caracteres.txt build/caracteres
	build/caracteres $< $@
build/charset.c: rom/charset_libre.rom
	{ echo '#include "ef9365.h"'; echo 'const uint8_t open_charset[EF_CHARSET] = {'; od -An -v -tx1 $< | sed 's/\([0-9a-f][0-9a-f]\)/0x\1,/g'; echo '};'; } > $@
cartouches/terminal.rom: tools/terminal.c
	@mkdir -p cartouches build
	$(CC) $(CFLAGS) -o build/terminal $<
	build/terminal $@
test_modem: cartouches/terminal.rom rom/moniteur.bin
cartouches/serveur.rom: serveur/serveur.asm build/dos/asmram
	@mkdir -p cartouches build
	build/dos/asmram $< $@ -r C100 C4FF -s build/serveur.sym -L build/serveur.lst
cartouches/editeur.rom: editeur/editeur.asm build/dos/asmram
	@mkdir -p cartouches build
	build/dos/asmram $< $@ -r C100 C4FF -s build/editeur.sym -L build/editeur.lst
cartouches/nanopost.rom: nano/poste.asm build/dos/asmram
	@mkdir -p cartouches build
	build/dos/asmram $< $@ -r C100 C4FF -s build/nanopost.sym -L build/nanopost.lst
test_wifi: cartouches/serveur.rom rom/moniteur.bin
test_nanocart: cartouches/nanopost.rom rom/moniteur.bin
test_editeur: cartouches/editeur.rom rom/moniteur.bin
$(TESTS): %: $(B)/%
	$<
$(B)/tests/test_pads.o: tests/test_pads.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SDLF) -c -o $@ $<
$(B)/test_pads: $(B)/tests/test_pads.o $(B)/src/pads_sdl.o $(COREO)
	$(CC) $(LDFLAGS) -o $@ $^ $(SDLL) -lm -lpthread
test_pads: $(B)/test_pads
	$<
# Invasion, jeu sur cartouche : make invasion
build/dessins: tools/dessins.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
build/titre: tools/titre.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
IMAGES := $(patsubst %,jeux/invasion/%.txt,titre credits lune mars saturne espace ciel_lune ciel_mars ciel_saturne ciel_espace)
build/titre.inc: $(IMAGES) build/titre
	build/titre build/titre.bin $@ $(IMAGES)
build/dessins.inc: jeux/invasion/dessins.txt build/dessins
	build/dessins $< $@
build/dos/asmram: tools/asmram.c tools/asm6809.c
	@$(MAKE) --no-print-directory -C dos B=../build/dos ../build/dos/asmram
build/invasion.jeu: jeux/invasion/invasion.asm jeux/invasion/musique.asm build/dessins.inc build/titre.inc build/dos/asmram
	build/dos/asmram $< build/invasion.bin -r C100 E5FF -z invasion C100 E5FF -s build/invasion.sym -L build/invasion.lst
	head -c $$(( 0x$$(awk '$$1 == "fin" { print $$2 }' build/invasion.sym) - 0xC100 )) build/invasion.bin > $@
# le programme, puis les images
cartouches/invasion.rom: build/invasion.jeu
	@mkdir -p cartouches
	cat build/invasion.jeu build/titre.bin > $@
test_invasion: $(B)/test_invasion $(B)/test_supports cartouches/invasion.rom supports
	$(B)/test_invasion cartouches/invasion.rom build/invasion.sym jeux/invasion/titre.txt jeux/invasion/credits.txt
	$(B)/test_supports build/invasion.jeu build/invasion.sym build/titre.bin cassettes/invasion.wav disquettes/invasion.imd build/invasion-sqldos.imd
# les mêmes octets en cassette, et en disquette : elle démarre seule, et INVASION.CMD se lance aussi depuis un DOS
supports: cassettes/invasion.wav disquettes/invasion.imd build/invasion-sqldos.imd
build/cassette: tools/cassette.c src/storage/tape.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $^ -lm
cassettes/invasion.wav: build/invasion.jeu build/cassette
	@mkdir -p cassettes
	build/cassette creer $@ -l $$(awk '$$1 == "debut" { print $$2 }' build/invasion.sym) $<@C100 build/titre.bin@4000
build/INVASION.CMD: jeux/invasion/disquette.asm build/invasion.jeu build/dos/asmram
	awk '$$1 == "debut" { print "lance EQU $$" $$2 }' build/invasion.sym > build/invasion.equ
	od -An -v -tx1 build/invasion.jeu | sed 's/ \(..\)/,$$\1/g; s/^,/        FCB /' > build/invasion.fcb
	od -An -v -tx1 build/titre.bin | sed 's/ \(..\)/,$$\1/g; s/^,/        FCB /' > build/titre.fcb
	build/dos/asmram $< $@ -l 1000 -z programme 1000 3FFF -z image 4000 BDFF
disquettes/invasion.imd: build/INVASION.CMD | dos
	@mkdir -p disquettes
	build/dos/disque creer $@ -n INVASION -v 1 -s   # simple densité : démarre plus vite avec le moniteur d'origine
	build/dos/disque ajouter $@ -b $< INVASION.CMD
	build/dos/disque amorce $@ build/dos/amorce.bin INVASION.CMD
	build/dos/disque controler $@
build/invasion-sqldos.imd: build/INVASION.CMD | dos
	cp build/dos/systeme.imd $@
	build/dos/disque ajouter $@ -b $< INVASION.CMD
# make invasion (cartouche), make invasion-cassette, make invasion-disquette ; l'ancien nom, invader, marche encore
ifneq ($(filter invasion invader,$(MAKECMDGOALS)),)
CART := cartouches/invasion.rom
ROM ?= libre
run: cartouches/invasion.rom
endif
ifneq ($(filter invasion-cassette invader-cassette,$(MAKECMDGOALS)),)
TAPE := cassettes/invasion.wav
ROM ?= libre
ARGS += --turbo-tape --type-keys e
run: cassettes/invasion.wav
endif
ifneq ($(filter invasion-disquette invader-disquette,$(MAKECMDGOALS)),)
ROM ?= libre
ARGS += --disk disquettes/invasion.imd --protect
run: disquettes/invasion.imd
endif
invasion invasion-cassette invasion-disquette invader invader-cassette invader-disquette: run
# make demo, ou make run demo : flocon de __sam__ ; DEMO=intro ou DEMO=technique : cartouches de J.-F. Del Nero
DEMO ?= flocon
ifneq ($(filter demo,$(MAKECMDGOALS)),)
CART := roms/$(if $(filter intro,$(DEMO)),squale_intro,$(if $(filter technique,$(DEMO)),squale_technical_demo,vccc2025)).rom
ifeq ($(filter intro technique,$(DEMO)),)
ARGS += --type-at 400 --type-keys '25/12/25\n                                        vccc2025\n'
endif
endif
# make jeu : disquette de jeux sous SQLDOS (roms/jeux.imd, non fournie) ; la date est passée toute seule
ifneq ($(filter jeu,$(MAKECMDGOALS)),)
ROM := libre
ARGS += --disk roms/jeux.imd --protect --type-at 1000 --type-keys '\n'
endif
demo jeu: run
run: phosquale
	./phosquale $(if $(ROM),--rom "$(ROM)") $(if $(CART),-c "$(CART)") $(if $(TAPE),-t "$(TAPE)") $(ARGS)
# exemples du manuel : make exemple NOM=bouge ; make nouveau NOM=monjeu crée exemples/monjeu.asm
NOM ?= bonjour
EXEMPLES := $(patsubst exemples/%.asm,build/exemples/%.rom,$(wildcard exemples/*.asm))
build/sprites: tools/sprites.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
build/exemples/%.inc: exemples/%.txt build/sprites
	@mkdir -p build/exemples
	build/sprites $< $@
build/exemples/%.rom: exemples/%.asm exemples/depart.inc exemples/outils.inc exemples/sprites.inc exemples/petit.inc $(patsubst exemples/%.txt,build/exemples/%.inc,$(wildcard exemples/*.txt)) build/dos/asmram
	@mkdir -p build/exemples
	build/dos/asmram $< build/exemples/$*.bin -r C100 DFFF -z $* C100 DFFF -s build/exemples/$*.sym -L build/exemples/$*.lst
	@awk '$$1 == "fin" && $$2 > "E000" { exit 1 }' build/exemples/$*.sym
	@mv build/exemples/$*.bin $@
exemples: $(EXEMPLES)
exemple: phosquale build/exemples/$(NOM).rom
	./phosquale --rom libre -c build/exemples/$(NOM).rom $(ARGS)
nouveau:
	@test ! -e exemples/$(NOM).asm || { echo "exemples/$(NOM).asm existe déjà"; exit 1; }
	cp exemples/modele.asm exemples/$(NOM).asm
	@echo "Modifier exemples/$(NOM).asm, puis : make exemple NOM=$(NOM)"
# make cassette NOM=bouge : exemples/bouge.asm en cassettes/bouge.wav ; make cassette FICHIER=jeu.bin ADRESSE=C100 [LANCEMENT=C12E] : n'importe quel programme, .CMD compris
# make essai-cassette NOM=bouge : la même, puis la charge dans l'émulateur ; make lire-cassette BANDE=x.wav
ifdef FICHIER
BANDE ?= cassettes/$(basename $(notdir $(FICHIER))).wav
cassette: build/cassette
	@mkdir -p cassettes
	build/cassette creer $(BANDE) $(if $(LANCEMENT),-l $(LANCEMENT)) $(if $(VOLUME),-v $(VOLUME)) $(FICHIER)$(if $(ADRESSE),@$(ADRESSE))
else
BANDE ?= cassettes/$(NOM).wav
cassette: build/exemples/$(NOM).rom build/cassette
	@mkdir -p cassettes
	head -c $$(( 0x$$(awk '$$1 == "fin" { print $$2 }' build/exemples/$(NOM).sym) - 0xC100 )) $< > build/exemples/$(NOM).jeu
	build/cassette creer $(BANDE) -l $$(awk '$$1 == "debut" { print $$2 }' build/exemples/$(NOM).sym) $(if $(VOLUME),-v $(VOLUME)) build/exemples/$(NOM).jeu@C100
endif
essai-cassette exemple-cassette: phosquale cassette
	./phosquale --rom libre -t $(BANDE) --turbo-tape --type-keys e $(ARGS)
lire-cassette: build/cassette
	build/cassette lire $(BANDE)
test_cassette: build/cassette phosquale exemples build/INVASION.CMD
	sh tests/test_cassette.sh build/cassette ./phosquale
test_exemples: $(B)/test_exemples exemples
	$(B)/test_exemples build/exemples
	@for s in 'fond G' 'chat' 'sprite a 2' 'sprite a 40 2' 'sprite a 2 2\n0' 'sprite a 2 1\n000' 'sprite a 2 1\n0x' 'sprite a 2 1\nglisse 0 0\n00' 'sprite a 2 1\nglisse 17 0\n00' 'sprite a 2 1\n..' 'police p\nlettre a' 'police p\nlettre A\n##' 'police p\nlettre A\n...\n...\n...\n...\n...' ''; do \
		printf "$$s\n" > build/faute.txt; if build/sprites build/faute.txt build/faute.inc 2>/dev/null; then echo "sprites : faute acceptée : $$s"; exit 1; fi; done; rm -f build/faute.txt; echo "outil sprites : OK"
# SQLDOS, le DOS libre (SQDOS jusqu'à la 0.39.0) : make dos fait build/dos/systeme.imd, make sqldos le démarre
dos:
	@$(MAKE) --no-print-directory -C dos B=../build/dos
sqldos: phosquale dos
	./phosquale --rom libre --disk build/dos/systeme.imd $(ARGS)
# ancien nom, jusqu'à la 0.39.0
sqdos: sqldos
# test_sqldos : tout sauf les coupures et la suite au hasard, que test-sqldos-long ajoute (six minutes en tout)
# SQLDOS et une disquette à soi, disquettes/travail.imd, créée la première fois et jamais refaite
travail: phosquale dos
	@mkdir -p disquettes
	@[ -f disquettes/travail.imd ] || build/dos/disque creer disquettes/travail.imd -n TRAVAIL -v 1 -d $$(date +%d/%m/%y)
	./phosquale --rom libre --disk $(firstword $(wildcard roms/jeux.imd) build/dos/systeme.imd) --disk2 disquettes/travail.imd $(ARGS)
# Dynastar 2.2, éditeur de texte de 1982, avec un module d'écran pour le Squale. Ses trois fichiers sont à mettre dans roms/dynastar (non versionnés)
build/dos/GOTOXY.GXY: dos/dynastar.asm | dos
	build/dos/asmram $< $@ -r 0100 0124
dynastar: phosquale dos build/dos/GOTOXY.GXY
	cp build/dos/systeme.imd build/dos/dynastar.imd
	for f in DS.CMD DYNASTAR.SYS INTERP15.SYS; do build/dos/disque ajouter build/dos/dynastar.imd -b roms/dynastar/$$f $$f || exit 1; done
	build/dos/disque ajouter build/dos/dynastar.imd -b build/dos/GOTOXY.GXY GOTOXY.SYS
	@mkdir -p disquettes
	@[ -f disquettes/travail.imd ] || build/dos/disque creer disquettes/travail.imd -n TRAVAIL -v 1 -d $$(date +%d/%m/%y)
	./phosquale --rom libre --disk build/dos/dynastar.imd --disk2 disquettes/travail.imd $(ARGS)
test-dynastar: $(B)/phosquale dos build/dos/GOTOXY.GXY
	sh tests/test_dynastar.sh $< $(B)/essai_dynastar
test_sqldos test-sqldos-long: $(B)/test_sqldos dos
	@mkdir -p $(B)/dos
	cp build/dos/systeme.imd build/dos/disque build/dos/*.CMD build/dos/*.SYS build/dos/amorce.bin build/dos/dos.sym rom/moniteur.bin dos/erreurs.txt dos/lisezmoi.txt $(B)/dos/
	$(B)/test_sqldos $(B)/dos $(if $(filter test_sqldos,$@),rapide)
test-sqldos-origine: phosquale dos $(B)/test_sqldos
	sh tests/test_sqldos_origine.sh ./phosquale build/dos $(B)/test_sqldos
contre-dos: test_sqldos
	sh dos/contre.sh $(B)/test_sqldos
test-cli: $(B)/phosquale
	sh tests/test_cli.sh $<
# relevé des écarts entre le moniteur d'origine et SQLMON, appels au hasard : make comparaison [GROUPE=texte]
$(B)/comparaison: $(B)/tests/comparaison.o $(COREO)
	$(CC) $(LDFLAGS) -o $@ $^ -lm -lpthread
comparaison: $(B)/comparaison rom/moniteur.bin
	@[ ! -f roms/sqmon_2r1.bin ] && echo "comparaison : roms/sqmon_2r1.bin absent, essai sauté" || $< roms/sqmon_2r1.bin rom/moniteur.bin $(or $(GROUPE),tous)
test-rom: $(B)/phosquale
	sh tests/test_rom.sh $<
test-flex: $(B)/phosquale
	sh tests/test_flex.sh $<
test-sbasic: $(B)/phosquale
	sh tests/test_sbasic.sh $<
test-libre: $(B)/phosquale
	sh tests/test_libre.sh $<
tests: $(TESTS) $(PADS) test_exemples test_cassette test_invasion test_sqldos test-sqldos-origine test-cli test-rom test-flex test-sbasic test-libre test-dynastar test-serveur test-prophet
# paquet Linux x86-64 dans build/paquet/phosquale : programme pour glibc 2.34 au moins, jeu, SQLDOS, notices en anglais, image du catalogue
VERSION := $(shell sed -n 's/.*PHOSQUALE_VERSION "\(.*\)"/\1/p' include/squale.h)
D := build/paquet
dist: phosquale dos cartouches/invasion.rom
	rm -rf $D && mkdir -p $D/phosquale
	$(CC) -O2 -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Iinclude -Isrc/io/nano $(SDLF) -include paquet/anciens.h -s -o $D/phosquale/phosquale $(CORE) $(APP) $(SDLL) -lm -lpthread
	cp cartouches/invasion.rom $D/phosquale/ && cp build/dos/systeme.imd $D/phosquale/sqldos.imd && cp LICENSE $D/phosquale/LICENSE.txt
	for f in INSTALL.txt NOTICE.txt desc.yaml; do sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/$$f > $D/phosquale/$$f; done
	sh tests/test_paquet.sh $D/phosquale
	mkdir -p $D/couvertures && python3 paquet/couverture.py $D/couvertures/phosquale.png PHOSQUALE "Apollo 7 Squale emulator" paquet/images/phosquale.jpg paquet/images/squale.png 10 74
# exécutable pour Windows, d'un seul fichier : make windows WINSDL=dossier x86_64-w64-mingw32 de SDL2-devel
WINCC ?= x86_64-w64-mingw32-gcc
WINDRES ?= x86_64-w64-mingw32-windres
WINCORE = $(filter-out src/io/nano/busnet.c,$(CORE)) paquet/windows/busnet.c
windows: build/moniteur.c build/charset.c
	@mkdir -p build/windows
	$(WINDRES) -Ipaquet paquet/windows.rc build/windows/manifeste.o
	$(WINCC) -O2 -std=gnu11 -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Iinclude -Isrc/io/nano -I$(WINSDL)/include/SDL2 -DHAVE_SDL2 -s -static -o build/windows/phosquale.exe $(WINCORE) $(APP) build/windows/manifeste.o $(WINSDL)/lib/libSDL2.a -lws2_32 -lpthread -lm -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lshell32 -lsetupapi -lversion -luuid
# compare l'exécutable Windows, sous Wine, à la version Linux
test-windows: phosquale windows cartouches/invasion.rom supports
	$(WINCC) -O2 -std=gnu11 -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Iinclude -Isrc/io/nano -static -o build/windows/test_menu.exe tests/test_menu.c $(WINCORE) build/windows/manifeste.o -lws2_32 -lpthread -lm
	sh tests/test_windows.sh ./phosquale build/windows/phosquale.exe build/windows/test_menu.exe
# paquet Windows, build/paquet/phosquale-VERSION-windows-x64.zip, essayé sous Wine ; après make dist, qui vide build/paquet
W := $D/phosquale-$(VERSION)-windows-x64
dist-windows: windows dos cartouches/invasion.rom
	rm -rf $W $W.zip && mkdir -p $W/licences $D/couvertures
	cp build/windows/phosquale.exe cartouches/invasion.rom $W/ && cp build/dos/systeme.imd $W/sqldos.imd
	sed 's/@VERSION@/$(VERSION)/g;s/$$/\r/' paquet/windows/INSTALL.txt > $W/INSTALL.txt
	sed 's/phosquale binary/phosquale.exe program/;s/^- SDL2 is not included.*/- SDL2 2.28.5, mingw-w64 and the GCC runtime are built in: see "licences".\n  libgcc: GPL 3 with the GCC Runtime Library Exception 3.1./;/^  *library of the system/d;/the binary uses the library/d' paquet/NOTICE.txt | sed 's/$$/\r/' > $W/NOTICE.txt
	sed 's/$$/\r/' LICENSE > $W/LICENSE.txt
	sed 's/$$/\r/' paquet/windows/SDL2.txt > $W/licences/SDL2.txt
	sed 's/$$/\r/' /usr/share/doc/mingw-w64-common/copyright > $W/licences/mingw-w64.txt
	sed 's/$$/\r/' /usr/share/doc/gcc-mingw-w64-base/copyright > $W/licences/gcc.txt
	cd $D && zip -q -r -X $(notdir $W).zip $(notdir $W)
	sh tests/test_paquet_windows.sh $W.zip
	sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/windows/desc.yaml > $W.yaml
	python3 paquet/couverture.py $D/couvertures/phosquale-windows.png PHOSQUALE "Squale emulator for Windows" paquet/images/phosquale.jpg paquet/images/squale.png 10 74
# les programmes du Squale lui-même, un dossier chacun dans build/paquet/squale
dist-squale: phosquale dos supports cartouches/invasion.rom rom/moniteur.bin
	rm -rf $D/squale && mkdir -p $D/squale/invasion-squale $D/squale/sqldos $D/squale/sqlmon
	cp cartouches/invasion.rom cassettes/invasion.wav disquettes/invasion.imd $D/squale/invasion-squale/
	cp build/dos/systeme.imd $D/squale/sqldos/sqldos.imd && cp rom/moniteur.bin $D/squale/sqlmon/sqlmon.bin
	for p in invasion-squale sqldos sqlmon; do cp LICENSE $D/squale/$$p/LICENSE.txt; \
	  sed 's/@VERSION@/$(VERSION)/g' paquet/squale/$$p.txt > $D/squale/$$p/README.txt; \
	  sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/squale/$$p.yaml > $D/squale/$$p/desc.yaml; done
	sh tests/test_paquet_squale.sh ./phosquale $D/squale
	mkdir -p $D/couvertures && python3 paquet/couverture.py $D/couvertures/invasion-squale.png INVASION "Space shooter for the Squale" paquet/images/invasion.jpg paquet/images/squale.png 218 204
	python3 paquet/couverture.py $D/couvertures/sqldos.png SQLDOS "Free FLEX-compatible DOS" paquet/images/sqldos.jpg paquet/images/squale.png 8 204
	python3 paquet/couverture.py $D/couvertures/sqlmon.png SQLMON "Free monitor ROM" paquet/images/sqlmon.jpg paquet/images/squale.png 14 80
# disquette Dynastar pour le catalogue ; il faut roms/dynastar, voir docs/squale/logiciels.md
$(B)/test_paquet_dynastar: $(B)/tests/test_paquet_dynastar.o $(COREO)
	$(CC) $(LDFLAGS) -o $@ $^ -lm -lpthread
dist-dynastar: $(B)/test_paquet_dynastar dos build/dos/GOTOXY.GXY
	[ "$$(cksum < roms/dynastar/DYNASTAR.SYS)" = "2943467690 14364" ]
	rm -rf $D/squale/dynastar-squale && mkdir -p $D/squale/dynastar-squale $D/couvertures
	cp build/dos/systeme.imd $D/squale/dynastar-squale/dynastar.imd
	for f in DS.CMD DYNASTAR.SYS INTERP15.SYS; do build/dos/disque ajouter $D/squale/dynastar-squale/dynastar.imd -b roms/dynastar/$$f $$f || exit 1; done
	build/dos/disque ajouter $D/squale/dynastar-squale/dynastar.imd -b build/dos/GOTOXY.GXY GOTOXY.SYS
	build/dos/disque ajouter $D/squale/dynastar-squale/dynastar.imd -t dos/dynastar.txt DYNASTAR.TXT
	cp LICENSE $D/squale/dynastar-squale/LICENSE.txt
	sed 's/@VERSION@/$(VERSION)/g' paquet/squale/dynastar-squale.txt > $D/squale/dynastar-squale/README.txt
	sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/squale/dynastar-squale.yaml > $D/squale/dynastar-squale/desc.yaml
	sh tests/test_paquet_dynastar.sh $< $D/squale/dynastar-squale
	python3 paquet/couverture.py $D/couvertures/dynastar-squale.png DYNASTAR "1982 text editor for the Squale" paquet/images/dynastar.png paquet/images/squale.png 212 150
# version pour navigateur, dans build/web ; la disquette atelier y est si make dist-atelier l'a faite. Il faut Emscripten.
EMCC ?= $(or $(shell command -v emcc),$(HOME)/emsdk/upstream/emscripten/emcc)
WEB := build/web
$(WEB)/coeur.js: web/web.c $(CORE) $(wildcard include/*.h src/*/*.h src/*/*/*.h)
	@mkdir -p $(WEB)
	$(EMCC) -O2 -std=c11 -D_GNU_SOURCE -Iinclude -Isrc/io/nano -Wall -Wextra -o $@ web/web.c $(CORE) -lm -sMODULARIZE -sEXPORT_NAME=Phosquale -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH \
	  -sDYNAMIC_EXECUTION=0 -sFORCE_FILESYSTEM -sEXPORTED_RUNTIME_METHODS=ccall,FS,HEAPU8,HEAP16
web: $(WEB)/coeur.js cartouches/invasion.rom dos
	rm -rf $(WEB)/supports && mkdir -p $(WEB)/supports
	cp web/index.html web/page.css web/page.js web/son.js web/icone.svg $(WEB)/
	cp LICENSE $(WEB)/LICENSE.txt
	cp cartouches/invasion.rom $(WEB)/supports/
	cp build/dos/systeme.imd $(WEB)/supports/sqldos.imd
	build/dos/disque creer $(WEB)/supports/vierge.imd -n TRAVAIL -v 1 -d $$(date +%d/%m/%y)
	[ ! -f $D/squale/atelier-squale/atelier.imd ] || cp $D/squale/atelier-squale/atelier.imd $(WEB)/supports/
	cd $(WEB)/supports && ls | sed 's/.*/"&"/' | paste -sd, | sed 's/.*/[&]/' > ../liste.json && mv ../liste.json .
run-web: web
	@mkdir -p $(DOSSIER)
	python3 tools/serveur.py $(DOSSIER) --page $(WEB)
# prête les disquettes d'un dossier au lecteur N: : make serveur [DOSSIER=disquettes]
DOSSIER ?= disquettes
serveur:
	@mkdir -p $(DOSSIER)
	python3 tools/serveur.py $(DOSSIER)
# mise en ligne des paquets sur Prophet, paquet/prophet.sh, essayée sur un faux serveur : rien ne part
test-prophet:
	bash tests/test_prophet.sh
test-serveur: dos
	python3 tests/test_serveur.py tools/serveur.py build/dos/disque build/dos/systeme.imd
test-web: web phosquale
	NODE_PATH=$${NODE_PATH:-$$(npm root -g)} node tests/test_web.js $(WEB) ./phosquale build/dos/disque $(B)/essai_web
	@if command -v xvfb-run >/dev/null; then GDK_BACKEND=x11 WEBKIT_DISABLE_COMPOSITING_MODE=1 xvfb-run -a -s '-screen 0 1400x900x24' python3 tests/test_web_webkit.py $(WEB) $(B)/essai_web; else echo 'webkit : non essayé, il manque xvfb-run'; fi
# disquette atelier : Dynastar, Dynasoft Pascal 1.5 et DynaForm, pour le catalogue ; il faut roms/dynastar et roms/pascal
A := $D/squale/atelier-squale
$(B)/seance: $(B)/tests/seance.o $(COREO)
	$(CC) $(LDFLAGS) -o $@ $^ -lm -lpthread
dist-atelier: $(B)/seance dos build/dos/GOTOXY.GXY
	cksum roms/dynastar/DS.CMD roms/dynastar/DYNASTAR.SYS roms/dynastar/DF.CMD roms/dynastar/DYNAFORM.SYS roms/pascal/PASCAL.CMD roms/pascal/RUN.CMD roms/pascal/PASCAL15.SYS roms/pascal/INTERP15.SYS | cmp - dos/atelier/sommes
	rm -rf $A && mkdir -p $A $D/couvertures
	cp build/dos/systeme.imd $A/atelier.imd
	for f in $$(cut -d' ' -f3 dos/atelier/sommes); do build/dos/disque ajouter $A/atelier.imd -b $$f $${f##*/} || exit 1; done
	build/dos/disque ajouter $A/atelier.imd -b build/dos/GOTOXY.GXY GOTOXY.SYS
	build/dos/disque ajouter $A/atelier.imd -t dos/atelier/atelier.txt ATELIER.TXT
	build/dos/disque ajouter $A/atelier.imd -t dos/atelier/bonjour.txt BONJOUR.TXT
	build/dos/disque ajouter $A/atelier.imd -t dos/atelier/lettre.txt LETTRE.TXT
	cp LICENSE $A/LICENSE.txt
	sed 's/@VERSION@/$(VERSION)/g' paquet/squale/atelier-squale.txt > $A/README.txt
	sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/squale/atelier-squale.yaml > $A/desc.yaml
	sh tests/test_paquet_atelier.sh $< $A
	python3 paquet/couverture.py $D/couvertures/atelier-squale.png ATELIER "Write, code, print on the Squale" paquet/images/atelier.jpg paquet/images/squale.png 220 206
clean:
	rm -rf build phosquale rom/moniteur.bin rom/charset_libre.rom
# image du lecteur N:, servie par le catalogue ; NET y va sans adresse. n.dsk doit rester le troisième fichier, dans l'ordre des noms : /files/n-squale/2
N := $D/squale/n-squale
SQLBASIC ?= ../SQLBasic/build/paquet/sqlbasic-squale/sqlbasic.cmd
dist-n: dos build/dos/GOTOXY.GXY
	cksum roms/dynastar/DS.CMD roms/dynastar/DYNASTAR.SYS roms/dynastar/DF.CMD roms/dynastar/DYNAFORM.SYS roms/pascal/PASCAL.CMD roms/pascal/RUN.CMD roms/pascal/PASCAL15.SYS roms/pascal/INTERP15.SYS | cmp - dos/atelier/sommes
	mkdir -p $N $D/couvertures
	build/dos/disque creer $D/n.imd -n SQNET -v 1 -d $$(date +%d/%m/%y)
	build/dos/disque ajouter $D/n.imd -t dos/atelier/n.txt LISEZMOI.TXT
	build/dos/disque ajouter $D/n.imd -b $(SQLBASIC) SQLBASIC.CMD
	for f in $$(cut -d' ' -f3 dos/atelier/sommes); do build/dos/disque ajouter $D/n.imd -b $$f $${f##*/} || exit 1; done
	build/dos/disque ajouter $D/n.imd -b build/dos/GOTOXY.GXY GOTOXY.SYS
	for f in ATELIER BONJOUR LETTRE; do build/dos/disque ajouter $D/n.imd -t dos/atelier/$$(echo $$f | tr A-Z a-z).txt $$f.TXT || exit 1; done
	build/dos/disque controler $D/n.imd
	build/dos/disque brut $D/n.imd $N/n.dsk
	cp LICENSE $N/LICENSE.txt
	sed 's/@VERSION@/$(VERSION)/g' paquet/squale/n-squale.txt > $N/README.txt
	sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/squale/n-squale.yaml > $N/desc.yaml
	python3 paquet/couverture.py $D/couvertures/n-squale.png "N:" "Network drive for the Squale" paquet/images/squale.png paquet/images/squale.png 220 206
-include $(shell find build -name '*.d' 2>/dev/null)
