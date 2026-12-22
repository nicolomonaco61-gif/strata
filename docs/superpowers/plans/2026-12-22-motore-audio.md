# Motore audio (fasi 1-2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans. Steps use checkbox syntax.

**Goal:** DSP core with 1-5 moving discharge points, plus an offline renderer for the listening gate.
**Architecture:** Header-only C++17, no JUCE. Each point extracts a band from the residual, distorts it at 4x, adds it back. Movement is a pure function of song position.
**Tech Stack:** C++17, CMake, numpy for test sounds.
**Spec:** Claude Doc 4ab78461-fb2d-414f-99e4-8ae7ac7d3680
**Execution:** native. JUCE plugin, graph and look are separate plans, after the listening gate.

## Global Constraints
- 1-5 points; width 1/6..3 octaves; random is repeatable; hard jumps settle in ~3 ms
- Sub clean 40-200 Hz, default on at 100 Hz (Linkwitz-Riley); dry path crosses it too
- 4x oversampling, dry delayed to match; no fixed bands

## Review Focus
- Silence in: silence out, no crackle (T3)
- NaN/overloaded input: output stays finite, <= 1.0 (T3)
- Mono in: both channels identical (T3)
- Host loop/jump: same position gives same movement (T1)
- 44.1/96 kHz and odd block sizes: same result for any block split (T3)

### Task 1: Movement (`core/Movement.h`)
Produces: `float moveValue(const Motion&, double beats, uint32_t seed, int stream)` in [-1,1]
- [x] Tests: pattern steps hard/smooth, random repeatable, range, irregularity ordered, negative beats
### Task 2: Filters, oversampler, discharge (`core/Dsp.h`, `core/Discharge.h`)
Produces: `Svf`, `Lr4`, `Oversampler4` (latency 32), `Discharge::process(x,...)`
- [x] Tests: below threshold silent; above fires; hysteresis; low voltage gates more than high
### Task 3: Engine (`core/Engine.h`)
Produces: `Engine::prepare(sr)`, `process(float* L, float* R, int n, double beats, double bpm)`
- [x] Tests: blend 0 null, sub level within 0.5 dB, no click on 1/32 jumps, Review Focus lines
### Task 4: Offline render (`tools/render.cpp`, `tools/demo.py`)
- [ ] (rendered; awaiting listening gate) Clean/processed bass, drums, melody; spectrogram check; listening gate
