# Mix Aura Pitch Corrector

JUCE C++17 project targeting VST3 and Standalone. The source has been corrected for malformed include lines; this CI build will validate compilation and pluginval before a binary is distributed.

Dependencies: JUCE 8.0.15 and Signalsmith Stretch (fetched by CMake).

Known limitations retained from the source: manual editing mode disables automatic correction but is not a piano-roll editor; YIN is monophonic and intended for isolated lead vocals; formant compensation is approximate. FL Studio listening tests are not yet claimed.
