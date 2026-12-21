# STRATA

Plugin di sound design spettrale (VST3 / AU) — ogni fascia di frequenze ha il suo tempo.

- `Source/StrataEngine.h` — motore spettrale (STFT, separazione tonale/rumore/transienti, fasce di tempo)
- `Source/PluginProcessor.*` — parametri, preset, collegamento con l'host
- `Source/PluginEditor.*` — interfaccia
- `.github/workflows/build-mac.yml` — compila su Mac (universal) e crea l'installer `.pkg`,
  pubblicato sul branch `builds`.

Font: Archivo e JetBrains Mono (SIL Open Font License, vedi `Resources/`).
