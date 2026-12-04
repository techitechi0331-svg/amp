juce_add_plugin(Iroha8Bit
  COMPANY_NAME "Studio Iroha"
  BUNDLE_ID "studio.iroha.synth.8bit"
  PLUGIN_MANUFACTURER_CODE Irha
  PLUGIN_CODE I8bt
  FORMATS VST3
  PRODUCT_NAME "IROHA 8BIT"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Synth)
target_sources(Iroha8Bit PRIVATE PluginProcessor.cpp)
target_include_directories(Iroha8Bit PRIVATE ../dsp)
target_compile_definitions(Iroha8Bit PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Iroha8Bit PRIVATE ise_core juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
