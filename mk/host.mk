# The host: a Windows CE program that puts the engine on the head unit's screen. It is built by
# clang against the OpenIHU SDK; the engine and the media player are joined behind it.

SENSUS_APPS := $(DEPS)/ayastrebov/sensus-apps/source
IHU_SDK     := $(SENSUS_APPS)/OpenIHU/sdk
BEARSSL     := $(SENSUS_APPS)/third_party/bearssl
HOST        := build/device/host

HOST_CC := clang -fno-strict-aliasing --target=thumbv7-pc-windows-msvc -mcpu=cortex-a9 -mthumb -mfpu=vfpv3-d16 -mno-unaligned-access \
  -fno-vectorize -fno-slp-vectorize -mno-movt -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -fshort-wchar \
  $(WARNINGS) -Isrc -I$(IHU_SDK)/include
TLS_FLAGS := -isystem src/host/net/libc -I$(BEARSSL)/inc -DBR_USE_WIN32_RAND=0 -DBR_USE_WIN32_TIME=0

HOST_HDR := $(shell find src/host src/abi -name '*.h')
HOST_OBJ := $(patsubst src/host/%.c,$(HOST)/%.o,$(shell find src/host -name '*.c' | LC_ALL=C sort)) \
            $(patsubst src/host/%.cpp,$(HOST)/%.o,$(shell find src/host -name '*.cpp' | LC_ALL=C sort)) \
            $(patsubst src/host/%.s,$(HOST)/%.o,$(shell find src/host -name '*.s' | LC_ALL=C sort)) \
            $(HOST)/sdk/ihulib.o $(HOST)/sdk/entry.o
TLS_OBJ  := $(patsubst $(BEARSSL)/src/%.c,$(HOST)/bearssl/%.o,$(shell find $(BEARSSL)/src -name '*.c' 2>/dev/null))

$(HOST)/net/%.o: src/host/net/%.c $(HOST_HDR)
	@mkdir -p $(@D)
	$(HOST_CC) $(TLS_FLAGS) -c $< -o $@

$(HOST)/%.o: src/host/%.c $(HOST_HDR)
	@mkdir -p $(@D)
	$(HOST_CC) -c $< -o $@

$(HOST)/%.o: src/host/%.cpp $(HOST_HDR)
	@mkdir -p $(@D)
	$(HOST_CC) -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -c $< -o $@

$(HOST)/%.o: src/host/%.s
	@mkdir -p $(@D)
	clang --target=thumbv7-pc-windows-msvc -mfpu=neon -c $< -o $@

# Without the SDK's log, which src/host/system/log.c replaces.
$(HOST)/sdk/ihulib.o: $(IHU_SDK)/crt/ihulib.c
	@mkdir -p $(@D)
	$(HOST_CC) -Dihu_log=ihu_sdk_log -Dihu_log_to_file=ihu_sdk_log_to_file -c $< -o $@

$(HOST)/sdk/entry.o: $(IHU_SDK)/crt/entry.s
	@mkdir -p $(@D)
	clang --target=thumbv7-pc-windows-msvc -c $< -o $@

$(HOST)/bearssl/%.o: $(BEARSSL)/src/%.c
	@mkdir -p $(@D)
	$(HOST_CC) $(TLS_FLAGS) -I$(BEARSSL)/src -w -c $< -o $@

$(HOST)/bearssl.lib: $(TLS_OBJ)
	rm -f $@ && llvm-ar rcs $@ $^

$(HOST)/lib/libihu_qt.a: src/host/qt.imports
	@mkdir -p $(@D)
	python3 $(IHU_SDK)/tools/ihu-cxximports.py $< --lib $(@D) --tmp $(HOST)/imports

build/device/host.exe: $(HOST_OBJ) $(HOST)/bearssl.lib $(HOST)/lib/libihu_qt.a
	lld-link /machine:arm /filealign:0x1000 /subsystem:windows /entry:ihu_arm_entry /nodefaultlib /base:0x10000 /Brepro /merge:.rdata=.data /out:$@ \
	  $^ $(HOST)/lib/Qt5Core.lib $(HOST)/lib/Qt5Gui.lib $(HOST)/lib/Qt5Quick.lib $(IHU_SDK)/lib/libihu_coredll.a $(IHU_SDK)/lib/coredll.lib
	python3 $(IHU_SDK)/tools/ihu-cefix.py $@
	python3 $(IHU_SDK)/tools/ihu-check.py $@

# Each part is linked for the first free address behind the one before it.
build/device/web.exe: build/device/host.exe tools/build/join.py
	$(MAKE) TARGET=device IMAGE_BASE=$$(python3 tools/build/join.py build/device/host.exe) build/device/engine.elf
	$(MAKE) TARGET=device IMAGE_BASE=$$(python3 tools/build/join.py build/device/host.exe build/device/engine.elf) build/device/media.elf
	python3 tools/build/join.py build/device/host.exe build/device/engine.elf build/device/media.elf $@
