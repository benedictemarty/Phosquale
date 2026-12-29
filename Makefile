# SPDX-License-Identifier: EUPL-1.2
# make | make SDL2=0 | make tests | make SANITIZE=1 tests | make run CART=jeu.rom | make run TAPE=jeu.wav
CC ?= cc
SDL2 ?= 1
B := build/sdl$(SDL2)$(if $(SANITIZE),-san)
CFLAGS ?= -O2 -g
override CFLAGS += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Wpedantic -Iinclude -MMD -MP
ifdef SANITIZE
override CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
LDFLAGS += -fsanitize=address,undefined
endif
CORE := src/systeme.c src/machine.c src/bootrom.c src/cpu/m6809.c src/video/ef9365.c src/audio/ay8910.c src/io/pia6821.c src/io/keyboard.c src/io/acia6850.c src/storage/tape.c src/storage/disk.c src/storage/state.c src/io/net.c src/io/modem.c src/io/wifi.c src/io/picowifi/pont.c src/io/picowifi/at_modem.c src/io/printer.c src/io/png.c src/io/wd1770.c src/debug/disasm.c src/debug/debug.c src/config.c src/ui/menu.c build/moniteur.c build/charset.c
APP := src/main.c
ifeq ($(SDL2),1)
APP += src/frontend_sdl.c src/pads_sdl.c
PADS := test_pads
SDLF := $(shell pkg-config --cflags sdl2) -DHAVE_SDL2
SDLL := $(shell pkg-config --libs sdl2)
endif
COREO := $(CORE:%.c=$(B)/%.o)
APPO := $(APP:%.c=$(B)/%.o)
TESTS := test_m6809 test_ef9365 test_tape test_disk test_machine test_monitor test_debug test_menu test_state test_printer test_pen test_modem test_wifi test_rom_libre

.PHONY: exemple exemples nouveau exemple-cassette cassette essai-cassette lire-cassette test_cassette test_exemples test_pads all run demo jeu invasion invasion-cassette invasion-disquette invader invader-cassette invader-disquette supports test_invasion poker poker-cassette poker-disquette supports-poker test_poker dos sqdos travail test_sqdos test-sqdos-long test-sqdos-origine contre-dos dist dist-squale dist-windows windows test-windows tests test-cli test-rom test-libre comparaison clean FORCE $(TESTS)
all: phosquale cartouches/terminal.rom cartouches/invasion.rom supports cartouches/poker.rom supports-poker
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
	$(B)/test_supports build/invasion.jeu build/invasion.sym build/titre.bin cassettes/invasion.wav disquettes/invasion.imd build/invasion-sqdos.imd
# les mêmes octets en cassette, et en disquette : elle démarre seule, et INVASION.CMD se lance aussi depuis un DOS
supports: cassettes/invasion.wav disquettes/invasion.imd build/invasion-sqdos.imd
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
build/invasion-sqdos.imd: build/INVASION.CMD | dos
	cp build/dos/systeme.imd $@
	build/dos/disque ajouter $@ -b $< INVASION.CMD
# Poker, jeu sur cartouche : make poker ; cartes.txt vient de jeux/poker/cartes.py
build/cartes: tools/cartes.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
build/cartes.inc: jeux/poker/cartes.txt build/cartes
	build/cartes build/cartes.bin $@ $<
build/poker.jeu: jeux/poker/poker.asm jeux/poker/textes.asm build/cartes.inc build/dos/asmram
	build/dos/asmram $< build/poker.bin -r C100 E5FF -z poker C100 E5FF -s build/poker.sym -L build/poker.lst
	head -c $$(( 0x$$(awk '$$1 == "fin" { print $$2 }' build/poker.sym) - 0xC100 )) build/poker.bin > $@
cartouches/poker.rom: build/poker.jeu
	@mkdir -p cartouches
	cat build/poker.jeu build/cartes.bin > $@
supports-poker: cassettes/poker.wav disquettes/poker.imd build/poker-sqdos.imd
cassettes/poker.wav: build/poker.jeu build/cassette
	@mkdir -p cassettes
	build/cassette creer $@ -l $$(awk '$$1 == "debut" { print $$2 }' build/poker.sym) $<@C100 build/cartes.bin@4000
build/POKER.CMD: jeux/poker/disquette.asm build/poker.jeu build/dos/asmram
	awk '$$1 == "debut" { print "lance EQU $$" $$2 }' build/poker.sym > build/poker.equ
	od -An -v -tx1 build/poker.jeu | sed 's/ \(..\)/,$$\1/g; s/^,/        FCB /' > build/poker.fcb
	od -An -v -tx1 build/cartes.bin | sed 's/ \(..\)/,$$\1/g; s/^,/        FCB /' > build/cartes.fcb
	build/dos/asmram $< $@ -l 1000 -z programme 1000 3FFF -z cartes 4000 BDFF
disquettes/poker.imd: build/POKER.CMD | dos
	@mkdir -p disquettes
	build/dos/disque creer $@ -n POKER -v 1 -s
	build/dos/disque ajouter $@ -b $< POKER.CMD
	build/dos/disque amorce $@ build/dos/amorce.bin POKER.CMD
	build/dos/disque controler $@
build/poker-sqdos.imd: build/POKER.CMD | dos
	cp build/dos/systeme.imd $@
	build/dos/disque ajouter $@ -b $< POKER.CMD
# make test_poker TOUT=TOUT : toutes les mains, au lieu d'une sur 41
test_poker: $(B)/test_poker cartouches/poker.rom supports-poker
	$(B)/test_poker cartouches/poker.rom build/poker.sym jeux/poker/cartes.txt $(TOUT)
	$(B)/test_poker SUPPORTS build/poker.jeu build/poker.sym build/cartes.bin cassettes/poker.wav disquettes/poker.imd build/poker-sqdos.imd
ifneq ($(filter poker,$(MAKECMDGOALS)),)
CART := cartouches/poker.rom
ROM ?= libre
run: cartouches/poker.rom
endif
ifneq ($(filter poker-cassette,$(MAKECMDGOALS)),)
TAPE := cassettes/poker.wav
ROM ?= libre
ARGS += --turbo-tape --type-keys e
run: cassettes/poker.wav
endif
ifneq ($(filter poker-disquette,$(MAKECMDGOALS)),)
ROM ?= libre
ARGS += --disk disquettes/poker.imd --protect
run: disquettes/poker.imd
endif
poker poker-cassette poker-disquette: run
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
# make jeu : disquette de jeux sous SQDOS (roms/jeux.imd, non fournie) ; la date est passée toute seule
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
# SQDOS, le DOS libre : make dos fait build/dos/systeme.imd, make sqdos le démarre
dos:
	@$(MAKE) --no-print-directory -C dos B=../build/dos
sqdos: phosquale dos
	./phosquale --rom libre --disk build/dos/systeme.imd $(ARGS)
# test_sqdos : tout sauf les coupures et la suite au hasard, que test-sqdos-long ajoute (six minutes en tout)
# SQDOS et une disquette à soi, disquettes/travail.imd, créée la première fois et jamais refaite
travail: phosquale dos
	@mkdir -p disquettes
	@[ -f disquettes/travail.imd ] || build/dos/disque creer disquettes/travail.imd -n TRAVAIL -v 1 -d $$(date +%d/%m/%y)
	./phosquale --rom libre --disk $(firstword $(wildcard roms/jeux.imd) build/dos/systeme.imd) --disk2 disquettes/travail.imd $(ARGS)
test_sqdos test-sqdos-long: $(B)/test_sqdos dos
	@mkdir -p $(B)/dos
	cp build/dos/systeme.imd build/dos/disque build/dos/*.CMD build/dos/*.SYS build/dos/amorce.bin build/dos/dos.sym rom/moniteur.bin dos/erreurs.txt dos/lisezmoi.txt $(B)/dos/
	$(B)/test_sqdos $(B)/dos $(if $(filter test_sqdos,$@),rapide)
test-sqdos-origine: phosquale dos
	sh tests/test_sqdos_origine.sh ./phosquale build/dos
contre-dos: test_sqdos
	sh dos/contre.sh $(B)/test_sqdos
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
tests: $(TESTS) $(PADS) test_exemples test_cassette test_invasion test_poker test_sqdos test-sqdos-origine test-cli test-rom test-flex test-sbasic test-libre
# paquet Linux x86-64 dans build/paquet/phosquale : programme pour glibc 2.34 au moins, jeu, SQDOS, notices en anglais, image du catalogue
VERSION := $(shell sed -n 's/.*PHOSQUALE_VERSION "\(.*\)"/\1/p' include/squale.h)
D := build/paquet
dist: phosquale dos cartouches/invasion.rom
	rm -rf $D && mkdir -p $D/phosquale
	$(CC) -O2 -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Iinclude $(SDLF) -include paquet/anciens.h -s -o $D/phosquale/phosquale $(CORE) $(APP) $(SDLL) -lm -lpthread
	cp cartouches/invasion.rom $D/phosquale/ && cp build/dos/systeme.imd $D/phosquale/sqdos.imd && cp LICENSE $D/phosquale/LICENSE.txt
	for f in INSTALL.txt NOTICE.txt desc.yaml; do sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/$$f > $D/phosquale/$$f; done
	sh tests/test_paquet.sh $D/phosquale
	mkdir -p $D/couvertures && python3 paquet/couverture.py $D/couvertures/phosquale.png PHOSQUALE "Apollo 7 Squale emulator" paquet/images/phosquale.jpg paquet/images/squale.png 10 74
# exécutable pour Windows, d'un seul fichier : make windows WINSDL=dossier x86_64-w64-mingw32 de SDL2-devel
WINCC ?= x86_64-w64-mingw32-gcc
WINDRES ?= x86_64-w64-mingw32-windres
windows: build/moniteur.c build/charset.c
	@mkdir -p build/windows
	$(WINDRES) -Ipaquet paquet/windows.rc build/windows/manifeste.o
	$(WINCC) -O2 -std=gnu11 -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Iinclude -I$(WINSDL)/include/SDL2 -DHAVE_SDL2 -s -static -o build/windows/phosquale.exe $(CORE) $(APP) build/windows/manifeste.o $(WINSDL)/lib/libSDL2.a -lws2_32 -lpthread -lm -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lshell32 -lsetupapi -lversion -luuid
# compare l'exécutable Windows, sous Wine, à la version Linux
test-windows: phosquale windows cartouches/invasion.rom supports
	$(WINCC) -O2 -std=gnu11 -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Iinclude -static -o build/windows/test_menu.exe tests/test_menu.c $(CORE) build/windows/manifeste.o -lws2_32 -lpthread -lm
	sh tests/test_windows.sh ./phosquale build/windows/phosquale.exe build/windows/test_menu.exe
# paquet Windows, build/paquet/phosquale-VERSION-windows-x64.zip, essayé sous Wine ; après make dist, qui vide build/paquet
W := $D/phosquale-$(VERSION)-windows-x64
dist-windows: windows dos cartouches/invasion.rom
	rm -rf $W $W.zip && mkdir -p $W/licences $D/couvertures
	cp build/windows/phosquale.exe cartouches/invasion.rom $W/ && cp build/dos/systeme.imd $W/sqdos.imd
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
	rm -rf $D/squale && mkdir -p $D/squale/invasion-squale $D/squale/sqdos $D/squale/sqlmon
	cp cartouches/invasion.rom cassettes/invasion.wav disquettes/invasion.imd $D/squale/invasion-squale/
	cp build/dos/systeme.imd $D/squale/sqdos/sqdos.imd && cp rom/moniteur.bin $D/squale/sqlmon/sqlmon.bin
	for p in invasion-squale sqdos sqlmon; do cp LICENSE $D/squale/$$p/LICENSE.txt; \
	  sed 's/@VERSION@/$(VERSION)/g' paquet/squale/$$p.txt > $D/squale/$$p/README.txt; \
	  sed 's/@VERSION@/$(VERSION)/g;s/@DATE@/'$$(date +%F)'/' paquet/squale/$$p.yaml > $D/squale/$$p/desc.yaml; done
	sh tests/test_paquet_squale.sh ./phosquale $D/squale
	mkdir -p $D/couvertures && python3 paquet/couverture.py $D/couvertures/invasion-squale.png INVASION "Space shooter for the Squale" paquet/images/invasion.jpg paquet/images/squale.png 218 204
	python3 paquet/couverture.py $D/couvertures/sqdos.png SQDOS "Free FLEX-compatible DOS" paquet/images/sqdos.jpg paquet/images/squale.png 8 204
	python3 paquet/couverture.py $D/couvertures/sqlmon.png SQLMON "Free monitor ROM" paquet/images/sqlmon.jpg paquet/images/squale.png 14 80
clean:
	rm -rf build phosquale rom/moniteur.bin rom/charset_libre.rom
-include $(shell find build -name '*.d' 2>/dev/null)
