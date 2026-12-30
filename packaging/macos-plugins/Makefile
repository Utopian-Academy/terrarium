NAME = terrarium-vat
DPF_TARGET_DIR = bin
FILES_DSP = plugin/TerrariumPlugin.cpp src/terrarium_core.cpp src/terrarium_audio.cpp src/terrarium_patch.cpp
FILES_UI = plugin/TerrariumUI.cpp
CXXFLAGS += -std=c++17 -Isrc -Iplugin
include plugin/dpf/Makefile.plugins.mk
CXXFLAGS += $(EDITOR_FLAGS)
