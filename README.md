# Briciola
Distortion made of 1-5 points that move through the spectrum. VST3 and AU, C++17, JUCE 8.0.4.

- `core/` audio engine, no dependencies
- `Source/` plugin and interface
- `tests/` engine and plugin checks

Build: clone JUCE 8.0.4 into `JUCE/`, then `cmake -B build && cmake --build build`. On macOS, `packaging/make_pkg.sh` makes the installer.
Fonts: Familjen Grotesk and Rubik, SIL Open Font License (see `Resources/`).
