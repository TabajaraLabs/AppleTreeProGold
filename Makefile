SRC = src/atpg.c src/plat_a2.c src/a2io.s
all: build/ATPG.SYSTEM build/appletree.po test/atpg_linux
build/ATPG.SYSTEM: $(SRC) src/plat.h src/vlsort.inc src/vlbuild.inc src/atpg.cfg
	mkdir -p build
	cl65 -t apple2 -C src/atpg.cfg -Os -Cl -Wl -D,__STACKSIZE__=0x300 -m build/atpg.map -o $@ $(SRC)
build/appletree.po: build/ATPG.SYSTEM tools/mkpo.py
	python3 tools/mkpo.py -b tools/prodos/BOOTBLOCK $@ APPLETREE tools/prodos/PRODOS:FF:0000 build/ATPG.SYSTEM:FF:2000 tools/prodos/BASIC.SYSTEM:FF:2000
test/atpg_linux: src/atpg.c src/plat_linux.c src/plat.h
	gcc -O1 -o $@ src/atpg.c src/plat_linux.c
clean:
	rm -rf build test/atpg_linux
