#ifndef MEASURE_INFO_H
#define MEASURE_INFO_H

#include <string>
#include <vector>

#include "NoteData.h"
#include "TimingData.h"

struct MusicalMeasure {
  int start_row_;
  int end_row_;
  int notes_ = 0;
  // Equivalent note rows in four quarter notes, preserving stream thresholds.
  float GetDensity() const {
    return notes_ * 4.0f * ROWS_PER_BEAT / (end_row_ - start_row_);
  }
};

// Canonical musical bars. Signature changes terminate the preceding bar.
std::vector<MusicalMeasure> CalculateMusicalMeasures(
    const NoteData& notes, const TimingData& timing);

struct MeasureInfo {
  int measure_count_;
  float peak_nps_;
  std::vector<float> nps_per_measure_;
  std::vector<int> notes_per_measure_;
  std::vector<int> stream_density_per_measure_;

  MeasureInfo() { Zero(); }

  void Zero() {
    measure_count_ = 0;
    peak_nps_ = 0;
    nps_per_measure_.clear();
    notes_per_measure_.clear();
    stream_density_per_measure_.clear();
  }

  static void CalculateMeasureInfo(
      const NoteData& in, TimingData* timing, MeasureInfo& out);
};

#endif
