#pragma once

#define PLUG_NAME "BeatVernier"
#define PLUG_CLASS_NAME BeatVernier
#define PLUG_MFR "BeatVernier"
#define PLUG_VERSION_HEX 0x00010100
#define PLUG_VERSION_STR "1.1"
#define PLUG_UNIQUE_ID 'BtVr'
#define PLUG_MFR_ID 'BsKm'
#define PLUG_URL_STR "https://github.com/beomsangkim/BeatVernier"
#define PLUG_EMAIL_STR ""
#define PLUG_COPYRIGHT_STR "BeatVernier contributors"
#define BUNDLE_NAME "BeatVernier"
#define BUNDLE_MFR "beomsangkim"
#define BUNDLE_DOMAIN "com"
#define SHARED_RESOURCES_SUBPATH "BeatVernier"
#define PLUG_CHANNEL_IO "1-1 2-2"
#define PLUG_LATENCY 0
#define PLUG_TYPE 0
#define PLUG_DOES_MIDI_IN 0
#define PLUG_DOES_MIDI_OUT 0
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 0
#define PLUG_HAS_UI 1
#ifdef BV_PIXEL
#define PLUG_WIDTH (640 * BV_SCALE)
#define PLUG_HEIGHT (360 * BV_SCALE)
#else
#define PLUG_WIDTH 760
#define PLUG_HEIGHT 565
#endif
#define PLUG_FPS 60
#define PLUG_SHARED_RESOURCES 0
#define PLUG_HOST_RESIZE 0
#define VST3_SUBCATEGORY "Fx|Analyzer"
#define CLAP_MANUAL_URL PLUG_URL_STR
#define CLAP_SUPPORT_URL PLUG_URL_STR "/issues"
#define CLAP_DESCRIPTION "Micro-timing analyzer"
#define CLAP_FEATURES "audio-effect", "analyzer"
#define APP_NUM_CHANNELS 2
#define APP_N_VECTOR_WAIT 0
#define APP_MULT 1
#define APP_COPY_AUV3 0
#define APP_SIGNAL_VECTOR_SIZE 64
