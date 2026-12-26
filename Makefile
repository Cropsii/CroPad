VITASDK ?= $(HOME)/vitasdk
export PATH := $(VITASDK)/bin:$(PATH)
CC = arm-vita-eabi-gcc
HOST_CC ?= cc
HOST_SAN = -fsanitize=address,undefined
ifeq ($(shell uname -s),Linux)
HOST_SAN += -no-pie
endif
C = -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -Wl,-q -Isrc
KLIBS = -lSceBtForDriver_stub -lSceSysclibForDriver_stub -lSceThreadmgrForDriver_stub -lSceSysrootForDriver_stub -lSceSysrootForKernel_stub -ltaihenForKernel_stub -lSceModulemgrForKernel_363_stub -lgcc
LIBS = -lSceCtrl_stub -lSceDisplay_stub -lSceSysmem_stub -lSceTouch_stub -lScePower_stub -lSceKernelModulemgr_stub -lSceProcessmgr_stub -lSceAppMgr_stub
CORE = src/core.c src/sdp.c src/ds4/ds4.c
.DELETE_ON_ERROR:
.PHONY: all clean test
ID := $(shell awk '/define TITLEID /{gsub(/"/,"",$$3);print $$3}' src/pad.h)
AREA := assets/livearea/contents
VERSION := $(shell python3 tools/version.py version)
SFO_VERSION := $(shell python3 tools/version.py sfo)
ifeq ($(VERSION),)
$(error Invalid src/version.h)
endif
VPK := CroPad-$(VERSION).vpk
all: $(VPK)
build:
	mkdir -p build
src/record.inc: tools/sdp.py src/ds4/ds4.c
	python3 tools/sdp.py
build/bt.elf: src/driver.c src/pc.h src/ds4/ds4.h src/ds_extra.h src/rate.h src/layout.h src/pad.h src/driver_init.h $(CORE) src/record.inc | build
	$(CC) $(C) -mgeneral-regs-only -fno-tree-vectorize -D__vita_kernel__ -nostdlib -Wl,-e,module_start -fno-builtin src/driver.c $(CORE) $(KLIBS) -o $@
build/cropadbt141.skprx: build/bt.elf exports.yml
	vita-elf-create -e exports.yml $< build/bt.velf
	vita-make-fself -c build/bt.velf $@
build/stubs/libcropadbt141_stub.a: build/bt.elf exports.yml
	vita-elf-export k build/bt.elf exports.yml build/imports.yml
	vita-libs-gen build/imports.yml build/stubs
	$(MAKE) -C build/stubs
build/eboot.bin: src/app.c src/pc.h src/pc_store.h src/session.h src/startup_log.h src/driver_init.h src/file_issue.h src/launch.h src/recovery.h src/ui.h src/graphics.h src/labels.h src/icons.inc src/label_store.h src/label_ui.h src/rate.h src/sampling.h src/settings.h src/pad.h assets/font.inc src/version.h | build
	$(CC) $(C) -DLAUNCHER $< $(LIBS) -lSceVshBridge_stub_weak -ltaihen_stub_weak -lSceIofilemgr_stub -o build/launch.elf
	vita-elf-create build/launch.elf build/launch.velf
	vita-make-fself -c build/launch.velf $@
build/live.self: src/app.c src/pc.h src/pc_store.h src/render.h src/sensors.h src/ds_extra.h src/session.h src/startup_log.h src/driver_init.h src/file_issue.h src/launch.h src/recovery.h src/ui.h src/graphics.h src/labels.h src/icons.inc src/label_store.h src/label_ui.h src/rate.h src/sampling.h src/settings.h src/pad.h assets/font.inc src/version.h build/stubs/libcropadbt141_stub.a
	$(CC) $(C) $< $(LIBS) -lSceMotion_stub -lSceKernelThreadMgr_stub -lSceIofilemgr_stub -Lbuild/stubs -lcropadbt141_stub -o build/live.elf
	vita-elf-create build/live.elf build/live.velf
	vita-make-fself -c build/live.velf $@
build/param.sfo: Makefile src/pad.h src/version.h tools/version.py | build
	vita-mksfoex -s TITLE_ID=$(ID) -s APP_VER=$(SFO_VERSION) -s CATEGORY=gd CroPad $@
$(VPK): build/eboot.bin build/live.self build/cropadbt141.skprx build/param.sfo assets/icon0.png $(AREA)/template.xml $(AREA)/bg.png $(AREA)/startup.png tests/package.py tools/repack.py tools/version.py
	vita-pack-vpk -s build/param.sfo -b build/eboot.bin -a build/cropadbt141.skprx=cropadbt141.skprx -a build/live.self=live.self -a assets/icon0.png=sce_sys/icon0.png -a $(AREA)/template.xml=sce_sys/livearea/contents/template.xml -a $(AREA)/startup.png=sce_sys/livearea/contents/startup.png -a $(AREA)/bg.png=sce_sys/livearea/contents/bg.png $@
	python3 tools/repack.py $@
	python3 tests/package.py $@
test: tests/test.c src/pad.h $(CORE) src/record.inc | build
	python3 tests/report.py
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -Isrc $(CORE) tests/pressure.c -o build/pressure
	ASAN_OPTIONS=detect_leaks=0 ./build/pressure
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc tests/pcfiles.c -o build/pcfiles
	ASAN_OPTIONS=detect_leaks=0 ./build/pcfiles
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -Isrc $(CORE) tests/remember.c -o build/remember
	ASAN_OPTIONS=detect_leaks=0 ./build/remember
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -DDS_SIM -Isrc $(CORE) tests/remember.c -o build/remember-ds
	ASAN_OPTIONS=detect_leaks=0 ./build/remember-ds
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -Isrc $(CORE) tests/ds.c -o build/ds
	ASAN_OPTIONS=detect_leaks=0 python3 tests/wire.py
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc tests/rates.c -o build/rates
	ASAN_OPTIONS=detect_leaks=0 ./build/rates
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc -pthread tests/render.c -o build/render
	ASAN_OPTIONS=detect_leaks=0 ./build/render
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -Isrc $(CORE) tests/timing.c -o build/timing
	for mode in 0 1 2; do ASAN_OPTIONS=detect_leaks=0 ./build/timing $$mode || exit 1; done
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -Isrc $(CORE) tests/roam.c -o build/roam
	ASAN_OPTIONS=detect_leaks=0 ./build/roam
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc tests/recovery.c -o build/recovery
	ASAN_OPTIONS=detect_leaks=0 ./build/recovery
	$(HOST_CC) -std=c11 -O1 -g $(HOST_SAN) -Isrc tests/sim.c -o build/sim
	ASAN_OPTIONS=detect_leaks=0 ./build/sim
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc tests/settings.c -o build/settings
	ASAN_OPTIONS=detect_leaks=0 ./build/settings
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc tests/ui.c -o build/ui
	ASAN_OPTIONS=detect_leaks=0 ./build/ui
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Werror $(HOST_SAN) -Isrc tests/launch.c -o build/launch-test
	ASAN_OPTIONS=detect_leaks=0 ./build/launch-test
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Isrc tests/layout.c -o build/layout
	./build/layout
	$(HOST_CC) -std=c11 -Wall -Wextra -g -O1 $(HOST_SAN) -Isrc $(CORE) tests/test.c -o build/test
	ASAN_OPTIONS=detect_leaks=0 ./build/test
	$(HOST_CC) -std=c11 -g -O1 $(HOST_SAN) -Isrc $(CORE) tests/bridge.c -o build/bridge
	ASAN_OPTIONS=detect_leaks=0 ./build/bridge
clean:
	rm -rf build CroPad-*.vpk
