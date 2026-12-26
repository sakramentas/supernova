# SPDX-License-Identifier: MIT
#
# The media player: our own code in src/media on top of a small build of FFmpeg.

FFMPEG_DIR := $(BUILD)/ffmpeg
FFMPEG_LIB := $(addprefix $(FFMPEG_DIR)/,libavformat/libavformat.a libavcodec/libavcodec.a libswresample/libswresample.a libavutil/libavutil.a)
MEDIA_OBJ  := $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/media/*.cpp))

$(FFMPEG_DIR)/libavformat/libavformat.a:
	tools/build/build-ffmpeg.sh $(TARGET) $(FFMPEG_DIR) $(if $(ASAN),asan)

$(BUILD)/media/%.o: src/media/%.cpp $(wildcard src/media/*.h) src/abi/media_api.h $(FFMPEG_DIR)/libavformat/libavformat.a
	@mkdir -p $(@D)
	$(CXX) $(OPTFLAGS) -Isrc -I$(DEPS)/ffmpeg -I$(FFMPEG_DIR) -std=c++17 $(WARNINGS) -c $< -o $@

# On the device the player is a second program of the same kind, behind the engine.
$(BUILD)/media.elf: $(MEDIA_OBJ) $(BUILD)/platform/syscalls.o $(BUILD)/media-$(IMAGE_BASE).base
	$(CXX) $(DEVICE_LDFLAGS) -o $@ $(filter %.o,$^) $(FFMPEG_LIB)

# ---- the tests: the player on a simulated host, see tests/media/main.cpp ----
MEDIA_TEST_OBJ := $(patsubst tests/%.cpp,$(BUILD)/tests/%.o,$(wildcard tests/media/*.cpp))

$(BUILD)/tests/media/%.o: tests/media/%.cpp $(wildcard tests/media/*.h src/media/*.h) src/abi/media_api.h $(FFMPEG_DIR)/libavformat/libavformat.a
	@mkdir -p $(@D)
	$(CXX) $(OPTFLAGS) -Isrc -I$(DEPS)/ffmpeg -I$(FFMPEG_DIR) -std=c++17 $(WARNINGS) -c $< -o $@

$(BUILD)/tests/media-tests: $(MEDIA_TEST_OBJ) $(MEDIA_OBJ)
	$(CXX) $(OPTFLAGS) -o $@ $^ $(FFMPEG_LIB) -lm -lpthread
