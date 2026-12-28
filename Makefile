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
CORE := src/machine.c src/bootrom.c src/cpu/m6809.c src/video/ef9365.c src/audio/ay8910.c src/io/pia6821.c src/io/keyboard.c src/io/acia6850.c src/storage/tape.c src/storage/disk.c src/storage/state.c src/io/modem.c src/io/printer.c src/io/png.c src/io/wd1770.c src/debug/disasm.c src/debug/debug.c src/config.c src/ui/menu.c build/moniteur.c
APP := src/main.c
ifeq ($(SDL2),1)
APP += src/frontend_sdl.c
SDLF := $(shell pkg-config --cflags sdl2) -DHAVE_SDL2
SDLL := $(shell pkg-config --libs sdl2)
endif
COREO := $(CORE:%.c=$(B)/%.o)
APPO := $(APP:%.c=$(B)/%.o)
TESTS := test_m6809 test_ef9365 test_tape test_disk test_machine test_monitor test_debug test_menu test_state test_printer test_pen test_modem test_rom_libre

.PHONY: all run demo jeu abysses invader invader-cassette invader-disquette supports test_abysses dos sqdos test_sqdos contre-dos tests test-cli test-rom test-libre clean FORCE $(TESTS)
all: phosquale cartouches/terminal.rom cartouches/abysses.rom supports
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
cartouches/terminal.rom: tools/terminal.c
	@mkdir -p cartouches build
	$(CC) $(CFLAGS) -o build/terminal $<
	build/terminal $@
test_modem: cartouches/terminal.rom
$(TESTS): %: $(B)/%
	$<
# Abysses, jeu sur cartouche : make abysses, ou make invader
build/dessins: tools/dessins.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<
build/dessins.inc: jeux/abysses/dessins.txt build/dessins
	build/dessins $< $@
build/dos/asmram: tools/asmram.c tools/asm6809.c
	@$(MAKE) --no-print-directory -C dos B=../build/dos ../build/dos/asmram
cartouches/abysses.rom: jeux/abysses/abysses.asm build/dessins.inc build/dos/asmram
	@mkdir -p cartouches
	build/dos/asmram $< $@ -r C100 DFFF -z abysses C100 DFFF -s build/abysses.sym -L build/abysses.lst
test_abysses: $(B)/test_abysses $(B)/test_supports cartouches/abysses.rom supports
	$(B)/test_abysses cartouches/abysses.rom build/abysses.sym
	$(B)/test_supports build/abysses.jeu build/abysses.sym cassettes/abysses.wav disquettes/abysses.imd build/abysses-sqdos.imd
# les mêmes octets en cassette, et en disquette : elle démarre seule, et ABYSSES.CMD se lance aussi depuis un DOS
supports: cassettes/abysses.wav disquettes/abysses.imd build/abysses-sqdos.imd
build/abysses.jeu: cartouches/abysses.rom
	head -c $$(( 0x$$(awk '$$1 == "fin" { print $$2 }' build/abysses.sym) - 0xC100 )) $< > $@
build/cassette: tools/cassette.c src/storage/tape.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $^ -lm
cassettes/abysses.wav: build/abysses.jeu build/cassette
	@mkdir -p cassettes
	build/cassette $< C100 $$(awk '$$1 == "debut" { print $$2 }' build/abysses.sym) $@
build/ABYSSES.CMD: jeux/abysses/disquette.asm build/abysses.jeu build/dos/asmram
	awk '$$1 == "debut" { print "lance EQU $$" $$2 }' build/abysses.sym > build/abysses.equ
	od -An -v -tx1 build/abysses.jeu | sed 's/ \(..\)/,$$\1/g; s/^,/        FCB /' > build/abysses.fcb
	build/dos/asmram $< $@ -l 1000 -z disquette 1000 2FFF
disquettes/abysses.imd: build/ABYSSES.CMD | dos
	@mkdir -p disquettes
	build/dos/disque creer $@ -n ABYSSES -v 1 -s   # simple densité : l'amorce double densité échoue avec le moniteur d'origine
	build/dos/disque ajouter $@ -b $< ABYSSES.CMD
	build/dos/disque amorce $@ build/dos/amorce.bin ABYSSES.CMD
	build/dos/disque controler $@
build/abysses-sqdos.imd: build/ABYSSES.CMD | dos
	cp build/dos/systeme.imd $@
	build/dos/disque ajouter $@ -b $< ABYSSES.CMD
# make invader (cartouche), make invader-cassette, make invader-disquette
ifneq ($(filter abysses invader,$(MAKECMDGOALS)),)
CART := cartouches/abysses.rom
ROM ?= libre
run: cartouches/abysses.rom
endif
ifneq ($(filter invader-cassette,$(MAKECMDGOALS)),)
TAPE := cassettes/abysses.wav
ROM ?= libre
ARGS += --turbo-tape --type-keys e
run: cassettes/abysses.wav
endif
ifneq ($(filter invader-disquette,$(MAKECMDGOALS)),)
ROM ?= libre
ARGS += --disk disquettes/abysses.imd --protect
run: disquettes/abysses.imd
endif
abysses invader invader-cassette invader-disquette: run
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
# SQDOS, le DOS libre : make dos fait build/dos/systeme.imd, make sqdos le démarre
dos:
	@$(MAKE) --no-print-directory -C dos B=../build/dos
sqdos: phosquale dos
	./phosquale --rom libre --disk build/dos/systeme.imd $(ARGS)
test_sqdos: $(B)/test_sqdos dos
	@mkdir -p $(B)/dos
	cp build/dos/systeme.imd build/dos/disque build/dos/*.CMD build/dos/*.SYS build/dos/amorce.bin build/dos/dos.sym rom/moniteur.bin dos/erreurs.txt $(B)/dos/
	$(B)/test_sqdos $(B)/dos
contre-dos: test_sqdos
	sh dos/contre.sh $(B)/test_sqdos
test-cli: $(B)/phosquale
	sh tests/test_cli.sh $<
test-rom: $(B)/phosquale
	sh tests/test_rom.sh $<
test-flex: $(B)/phosquale
	sh tests/test_flex.sh $<
test-sbasic: $(B)/phosquale
	sh tests/test_sbasic.sh $<
test-libre: $(B)/phosquale
	sh tests/test_libre.sh $<
tests: $(TESTS) test_abysses test_sqdos test-cli test-rom test-flex test-sbasic test-libre
clean:
	rm -rf build phosquale rom/moniteur.bin
-include $(shell find build -name '*.d' 2>/dev/null)
