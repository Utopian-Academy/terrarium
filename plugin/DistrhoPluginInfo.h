#pragma once

#define DISTRHO_PLUGIN_BRAND   "Utopian Academy"
#define DISTRHO_PLUGIN_NAME    "Terrarium"
#define DISTRHO_PLUGIN_URI     "https://github.com/utopian-academy/terrarium"
#define DISTRHO_PLUGIN_CLAP_ID "academy.utopian.terrarium"

#define DISTRHO_PLUGIN_HAS_UI            1
#define DISTRHO_UI_USER_RESIZABLE        1
#define DISTRHO_UI_DEFAULT_WIDTH         600
#define DISTRHO_UI_DEFAULT_HEIGHT        600
#define DISTRHO_PLUGIN_IS_RT_SAFE        0
#define DISTRHO_PLUGIN_IS_SYNTH          0
#define DISTRHO_PLUGIN_NUM_INPUTS        0
#define DISTRHO_PLUGIN_AU_TYPE aumi
#ifdef TERRARIUM_AU
# define DISTRHO_PLUGIN_BRAND_ID UtAc
# define DISTRHO_PLUGIN_UNIQUE_ID Tera
# define DISTRHO_PLUGIN_NUM_OUTPUTS 0
#else
# define DISTRHO_PLUGIN_NUM_OUTPUTS 2
#endif
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT   0
#define DISTRHO_PLUGIN_WANT_MIDI_OUTPUT  1
#define DISTRHO_PLUGIN_WANT_PROGRAMS     0
#define DISTRHO_PLUGIN_WANT_STATE        0
#define DISTRHO_PLUGIN_WANT_TIMEPOS      0


// CLAP-only: enabling this globally changes DPF's VST3 controller ABI.
#if defined(TERRARIUM_DIRECT_EDITOR)
# define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1
#endif
