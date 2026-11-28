#ifndef PITCHFACTOR_ACHCHID_CORE_H
#define PITCHFACTOR_ACHCHID_CORE_H

#include "rosic_Open303.h"

// Host reference, using the existing engine unchanged. No pedal I/O yet.
class AchchidCore {
public:
  rosic::Open303 synth;

  explicit AchchidCore(double sampleRate) {
    synth.setSampleRate(sampleRate);
    synth.setWaveform(0.0);
    synth.setCutoff(700.0);
    synth.setResonance(70.0);
    synth.setEnvMod(55.0);
    synth.setDecay(300.0);
    synth.setAccent(65.0);
  }

  void note(int pitch, bool accent, bool slide) {
    if (slide) synth.slide(pitch, accent);
    else synth.trigger(pitch, accent);
  }
  void release() { synth.release(); }
  void render(double* output, unsigned frames) {
    for (unsigned i = 0; i < frames; ++i) output[i] = synth.getSample();
  }
};

// Numeric signed Q1.23 sample. Storage/ABI on a 24-bit target is still to define.
// NaN is silenced; infinities and finite overloads saturate. Round to nearest,
// ties away from zero. This policy is ours, not a recovered Eventide convention.
inline long achchidQ23(double sample) {
  if (sample != sample) return 0;
  if (sample >= 8388607.0 / 8388608.0) return 8388607L;
  if (sample <= -1.0) return -8388608L;
  const double scaled = sample * 8388608.0;
  return static_cast<long>(scaled + (scaled < 0.0 ? -0.5 : 0.5));
}

#endif
