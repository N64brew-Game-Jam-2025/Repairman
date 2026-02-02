NAME = fps_test
TITLE = "fps_test"
BUILD_DIR = build
N64_INST = sdk
SRC = src

include $(N64_INST)/include/n64.mk
include $(N64_INST)/include/t3d.mk

N64_CFLAGS += -std=gnu2x -Os -I./include
N64_BINDIR = $(N64_INST)/bin
DSO_COMPRESS_LEVEL = 2

MAIN_SRC = $(wildcard $(SRC)/*.c)
MAIN_ELF_EXTERNS = $(BUILD_DIR)/$(NAME).externs

ASSETS_TEXTURES = $(wildcard assets/models/*.png)
ASSETS_MODELS = $(wildcard assets/models/*.glb)
ASSETS_TEXTURES_LEVEL = $(wildcard assets/models/level/*.png)
ASSETS_MODELS_LEVEL = $(wildcard assets/models/level/*.glb)
ASSETS_SFX = $(wildcard assets/sfx/*.wav)
ASSETS_CONV = \
	$(addprefix filesystem/models/,$(notdir $(ASSETS_TEXTURES:%.png=%.sprite))) \
	$(addprefix filesystem/models/,$(notdir $(ASSETS_MODELS:%.glb=%.t3dm))) \
	$(addprefix filesystem/models/level/,$(notdir $(ASSETS_TEXTURES_LEVEL:%.png=%.sprite))) \
	$(addprefix filesystem/models/level/,$(notdir $(ASSETS_MODELS_LEVEL:%.glb=%.t3dm))) \
	$(addprefix filesystem/sfx/,$(notdir $(ASSETS_SFX:%.wav=%.wav64)))

all : $(NAME).z64

$(BUILD_DIR)/$(NAME).dfs : $(ASSETS_CONV) # $(DSO_LIST)

$(BUILD_DIR)/$(NAME).elf : $(MAIN_SRC:%.c=$(BUILD_DIR)/%.o) #$(MAIN_ELF_EXTERNS)

$(NAME).z64 : N64_ROM_TITLE=$(TITLE)

$(NAME).z64 : $(BUILD_DIR)/$(NAME).dfs # $(BUILD_DIR)/$(NAME).msym

filesystem/models/%.sprite: assets/models/%.png
	@mkdir -p $(dir $@)
	@echo "    [SPRITE (MODEL)] $@"
	$(N64_BINDIR)/mksprite -o filesystem/models "$<"

filesystem/models/%.t3dm: assets/models/%.glb
	@mkdir -p $(dir $@)
	@echo "    [T3D-MODEL] $@"
	$(N64_BINDIR)/gltf_to_t3d "$<" $@
	$(N64_BINDIR)/mkasset -c 2 -o filesystem/models $@

filesystem/models/level/%.sprite: assets/models/level/%.png
	@mkdir -p $(dir $@)
	@echo "    [SPRITE (MODEL)] $@"
	$(N64_BINDIR)/mksprite -o filesystem/models/level "$<"

filesystem/models/level/%.t3dm: assets/models/level/%.glb
	@mkdir -p $(dir $@)
	@echo "    [T3D-MODEL] $@"
	$(N64_BINDIR)/gltf_to_t3d "$<" $@
	$(N64_BINDIR)/mkasset -c 2 -o filesystem/models/level $@

filesystem/sfx/%.wav64: assets/sfx/%.wav
	@mkdir -p $(dir $@)
	@echo "    [SFX] $@"
	$(N64_BINDIR)/audioconv64 --wav-compress 3 -o filesystem/sfx "$<"

clean :
	-rm -rf $(BUILD_DIR)/* *.z64 filesystem/*

.PHONY : all clean

-include $(wildcard $(BUILD_DIR)/*.d) $(wildcard $(BUILD_DIR)/*/*.d)
