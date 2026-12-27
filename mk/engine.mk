# The page engine and the libraries behind it: QuickJS-ng (JavaScript), litehtml with gumbo
# (HTML and CSS layout) and plutovg (drawing).

QUICKJS_OBJ := $(patsubst %,$(BUILD)/quickjs/%.o,quickjs libregexp libunicode dtoa)
LITEHTML_OBJ := $(patsubst $(LITEHTML)/src/%.cpp,$(BUILD)/litehtml/%.o,$(wildcard $(LITEHTML)/src/*.cpp)) \
                $(patsubst $(LITEHTML)/src/gumbo/src/%.c,$(BUILD)/gumbo/%.o,$(wildcard $(LITEHTML)/src/gumbo/src/*.c))
PLUTOVG_OBJ := $(patsubst $(PLUTOVG)/source/%.c,$(BUILD)/plutovg/%.o,$(wildcard $(PLUTOVG)/source/*.c))

ENGINE_SRC := $(shell find src/engine -name '*.cpp' | LC_ALL=C sort)
ENGINE_OBJ := $(patsubst src/%.cpp,$(BUILD)/%.o,$(ENGINE_SRC))
ENGINE_HDR := $(shell find src/engine src/abi -name '*.h') src/host/version.h
LITEHTML_HDR := $(wildcard $(LITEHTML)/include/litehtml/*.h)

LIB_OBJ := $(QUICKJS_OBJ) $(LITEHTML_OBJ) $(PLUTOVG_OBJ)

$(BUILD)/quickjs/%.o: $(QUICKJS)/%.c
	@mkdir -p $(@D)
	$(CC) $(OPTFLAGS) $(DEFINES) $(INCLUDES) -std=gnu11 -w -funsigned-char -c $< -o $@

$(BUILD)/gumbo/%.o: $(LITEHTML)/src/gumbo/src/%.c
	@mkdir -p $(@D)
	$(CC) $(OPTFLAGS) $(DEFINES) $(INCLUDES) -w -c $< -o $@

$(BUILD)/plutovg/%.o: $(PLUTOVG)/source/%.c
	@mkdir -p $(@D)
	$(CC) $(OPTFLAGS) $(DEFINES) $(INCLUDES) -w -c $< -o $@

$(BUILD)/litehtml/%.o: $(LITEHTML)/src/%.cpp $(LITEHTML_HDR)
	@mkdir -p $(@D)
	$(CXX) $(OPTFLAGS) $(DEFINES) $(INCLUDES) -std=c++17 -w -c $< -o $@

$(BUILD)/engine/%.o: src/engine/%.cpp $(ENGINE_HDR) $(LITEHTML_HDR)
	@mkdir -p $(@D)
	$(CXX) $(OPTFLAGS) $(DEFINES) $(INCLUDES) -std=c++17 $(WARNINGS) -c $< -o $@

# ---- the desktop program: the same engine with a small host of its own ----
DESKTOP_OBJ := $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/desktop/*.cpp))

$(BUILD)/desktop/%.o: src/desktop/%.cpp $(wildcard src/desktop/*.h) $(ENGINE_HDR)
	@mkdir -p $(@D)
	$(CXX) $(OPTFLAGS) $(DEFINES) $(INCLUDES) -std=c++17 $(WARNINGS) -c $< -o $@

$(BUILD)/supernova: $(ENGINE_OBJ) $(DESKTOP_OBJ) $(LIB_OBJ) $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/media/*.cpp))
	$(CXX) $(OPTFLAGS) -o $@ $^ $(FFMPEG_LIB) -lm -lpthread

# ---- the device program ----
# The engine is linked for a fixed address behind the host program, so that the unit's loader
# has nothing to move. IMAGE_BASE comes from tools/build/join.py.
IMAGE_BASE ?= 0x400000
DEVICE_LDFLAGS = -static -Wl,--image-base=$(IMAGE_BASE) -Wl,--gc-sections -Wl,-z,max-page-size=0x1000 -Wl,-e,engine_entry

PLATFORM_OBJ := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/platform/*.c))

$(BUILD)/platform/%.o: src/platform/%.c $(wildcard src/abi/*.h src/platform/*.h)
	@mkdir -p $(@D)
	$(CC) $(OPTFLAGS) $(DEFINES) $(INCLUDES) $(WARNINGS) -c $< -o $@

# A stamp named after the address: another address means another link.
$(BUILD)/%.base:
	@mkdir -p $(@D) && rm -f $(BUILD)/$(word 1,$(subst -, ,$*))-*.base
	@touch $@

$(BUILD)/engine.elf: $(ENGINE_OBJ) $(PLATFORM_OBJ) $(LIB_OBJ) $(BUILD)/engine-$(IMAGE_BASE).base
	$(CXX) $(DEVICE_LDFLAGS) -o $@ $(filter %.o,$^)
