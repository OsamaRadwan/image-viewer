W := .build/libwebp-1.6.0/src
C := .build/Little-CMS-lcms2.20
B := .build
CPPFLAGS := -I$(W) -I$(W)/.. -I$(C)/include -Isrc -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX
COMMON := -O2 -MMD -MP -ffunction-sections -fdata-sections
CFLAGS := $(COMMON) -DNDEBUG
CXXFLAGS := $(COMMON) -std=c++20 -Wall -Wextra -Wpedantic -Wno-missing-field-initializers -Werror=return-type
LDFLAGS := -static -Wl,--gc-sections,--no-insert-timestamp -s
LIBS := -lwindowscodecs -lole32 -loleaut32 -luuid -lshlwapi -lcomctl32 -lshell32 -ldwmapi -lgdi32 -luser32 -lcomdlg32 -ladvapi32 -luxtheme -lmsimg32
DSP := alpha_processing cpu dec dec_clip_tables filters lossless rescaler upsampling yuv
SSE := alpha_processing dec filters lossless rescaler upsampling yuv
UTIL := palette bit_reader_utils color_cache_utils filters_utils huffman_utils quant_levels_dec_utils rescaler_utils random_utils thread_utils utils
CODECS := $(wildcard $(W)/dec/*.c $(W)/demux/*.c $(C)/src/cms*.c) \
          $(addprefix $(W)/dsp/,$(addsuffix .c,$(DSP) $(addsuffix _sse2,$(SSE)))) \
          $(addprefix $(W)/utils/,$(addsuffix .c,$(UTIL)))
OBJECTS := $(CODECS:.c=.o)
IMAGE := $(B)/decode.o $(B)/paths.o $(B)/containers.o $(B)/view.o $(B)/workers.o $(B)/miniz.o
$(B)/containers.o: CPPFLAGS += -I$(B)/tinyexr-src/deps/miniz
UPDATER := $(B)/update.o $(B)/update_http.o
LIBS += -lbcrypt -lversion -lwinhttp
APP := $(B)/main.o $(B)/ui.o $(B)/settings.o $(UPDATER) $(B)/clipboard.o $(B)/delete_dialog.o $(B)/delete_action.o $(B)/recycle.o $(B)/prefetch.o $(IMAGE) $(B)/resource.o
TVG := $(B)/thorvg-src
TVGDIRS := $(addprefix $(TVG)/src/,common renderer renderer/cpu_engine loaders/lottie loaders/raw)
TVGFILES := $(foreach dir,$(TVGDIRS),$(wildcard $(dir)/*.cpp))
TVGFLAGS := -DTVG_STATIC -I$(TVG) -I$(TVG)/inc $(addprefix -I,$(TVGDIRS))
READERS := $(addprefix $(B)/reader-,module.o modern.o artwork.o raster.o exr.o mng.o lottie.o) $(B)/miniz.o
READERFLAGS := -I$(B)/heif235-src/libheif/api -I$(B)/jxl-bundle/x64-windows/include \
               -I$(B)/magick-src -I$(B)/raw-src -I$(B)/resvg-msys/ucrt64/include \
               -I$(B)/tinyexr-src -I$(B)/tinyexr-src/deps/miniz \
               -I$(B)/mng-msys/ucrt64/include -I$(B)/zlib-msys/ucrt64/include -I$(B)/libjpeg-msys/ucrt64/include
IMPORTS := $(addprefix $(B)/imports/,libMagickCore-7.Q16HDRI.a libraw_r.a libjxl.a heif.a) \
           $(B)/resvg-msys/ucrt64/lib/libresvg.dll.a $(B)/mng-msys/ucrt64/lib/libmng.dll.a

.PHONY: all test
OUTPUT ?= $(B)/ImageViewer.exe
all: $(OUTPUT) $(B)/codecs/ViewerFormats.dll
$(B)/codecs/ViewerFormats.dll: $(READERS) $(IMPORTS) $(B)/thorvg.a
	$(CXX) -shared $(LDFLAGS) $^ -lxmllite -lshlwapi -lole32 -luuid -o $@
$(B)/thorvg.a: $(TVGFILES:.cpp=.o)
	$(AR) rcs $@ $^
$(TVG)/%.o: $(TVG)/%.cpp $(TVG)/config.h
	$(CXX) $(COMMON) -std=c++17 -DNOMINMAX -DNDEBUG $(TVGFLAGS) -c $< -o $@
$(B)/reader-lottie.o: CPPFLAGS += -DTVG_STATIC -DNDEBUG -isystem $(TVG) -isystem $(TVG)/inc -isystem $(TVG)/src/common -isystem $(TVG)/src/loaders/lottie
$(B)/reader-%.o: src/codecs/%.cpp
	$(CXX) $(CPPFLAGS) $(READERFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/miniz.o: $(B)/tinyexr-src/deps/miniz/miniz.c
	$(CC) $(CFLAGS) -c $< -o $@
$(OUTPUT): $(APP) $(B)/codecs.a
	$(CXX) -municode -mwindows $(LDFLAGS) $^ $(LIBS) -o $@
$(B)/codecs.a: $(OBJECTS)
	$(AR) rcs $@ $^
$(B)/%.o: src/%.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/resource.o: assets/viewer.rc assets/app.manifest assets/viewer.ico assets/dialog_ids.h
	windres -I assets -i $< -o $@
$(B)/tests.o: tests/tests.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/tests.exe: $(B)/tests.o $(IMAGE) $(B)/codecs.a
	$(CXX) -municode $(LDFLAGS) $^ $(LIBS) -o $@
$(B)/encode-jxr.exe: tests/encode_jxr.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $< -lwindowscodecs -lole32 -luuid -o $@
$(B)/formats.o: tests/formats.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/formats.exe: $(B)/formats.o $(IMAGE) $(B)/codecs.a
	$(CXX) -municode $(LDFLAGS) $^ $(LIBS) -o $@
test: $(B)/tests.exe
	.build/tests.exe
-include $(wildcard $(B)/*.d)

$(B)/driver.o: src/main.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DVIEWER_TEST -c $< -o $@
$(B)/integration.o: tests/integration.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/test-dialog.o: tests/dialog.cpp src/delete_action.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/test-clipboard.o: tests/clipboard.cpp src/clipboard.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/integration.exe: $(B)/driver.o $(B)/integration.o $(B)/test-dialog.o $(B)/test-clipboard.o $(filter-out $(B)/main.o $(B)/clipboard.o $(B)/delete_action.o,$(APP)) $(B)/codecs.a
	$(CXX) -municode $(LDFLAGS) $^ $(LIBS) -o $@
.PHONY: integration
integration: $(B)/integration.exe
	.build/integration.exe
	.build/integration.exe clipboard

$(B)/test-recycle.o: tests/recycle.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/test-recycle.exe: $(B)/test-recycle.o $(B)/recycle.o $(IMAGE) $(B)/codecs.a
	$(CXX) -municode $(LDFLAGS) $^ $(LIBS) -o $@
.PHONY: test-recycle
test-recycle: $(B)/test-recycle.exe
	.build/test-recycle.exe

$(B)/native-dialog.o: tests/native_dialog.cpp src/delete_dialog.cpp src/settings.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/native-dialog.exe: $(B)/native-dialog.o $(B)/driver.o $(filter-out $(B)/main.o $(B)/delete_dialog.o $(B)/settings.o,$(APP)) $(B)/codecs.a
	$(CXX) -municode $(LDFLAGS) $^ $(LIBS) -o $@
.PHONY: test-native-dialog
test-native-dialog: $(B)/native-dialog.exe
	.build/native-dialog.exe

$(B)/updates.o: tests/updates.cpp src/update.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(B)/updates.exe: $(B)/updates.o $(B)/update_http.o $(B)/resource.o
	$(CXX) -municode $(LDFLAGS) $^ $(LIBS) -o $@
.PHONY: test-updates
test-updates: $(B)/updates.exe
	.build/updates.exe
