#include "MeasureInfo.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "NoteData.h"
#include "NoteTypes.h"
#include "RageUtil.h"

void MeasureInfo::CalculateMeasureInfo(
    const NoteData& in, TimingData* timing, MeasureInfo& out) {
  out.Zero();
  const auto measures = CalculateMusicalMeasures(in, *timing);
  for (const auto& measure : measures) {
    out.notes_per_measure_.push_back(measure.notes_);
    out.stream_density_per_measure_.push_back(
        static_cast<int>(std::floor(measure.GetDensity() + 0.0001f)));
    const float duration = timing->GetElapsedTimeFromBeatNoOffset(
                               NoteRowToBeat(measure.end_row_)) -
                           timing->GetElapsedTimeFromBeatNoOffset(
                               NoteRowToBeat(measure.start_row_));
    // Preserve the guard against near-zero durations caused by pathological
    // timing.
    const float nps = duration < 0.12f ? 0.f : measure.notes_ / duration;
    out.nps_per_measure_.push_back(nps);
    out.peak_nps_ = std::max(out.peak_nps_, nps);
  }
  out.measure_count_ = static_cast<int>(measures.size());
}

std::vector<MusicalMeasure> CalculateMusicalMeasures(
    const NoteData& notes, const TimingData& timing) {
  std::vector<MusicalMeasure> measures;
  const int last_row = notes.GetLastRow();
  for (int row = 0; row <= last_row;) {
    const int end = timing.GetNextMeasureRow(row);
    if (end <= row) {
      break;
    }
    measures.push_back({row, end, 0});
    row = end;
  }
  size_t measure = 0;
  int counted_row = -1;
  for (auto note = notes.GetTapNoteRangeAllTracks(0, MAX_NOTE_ROW);
       !note.IsAtEnd(); ++note) {
    const int row = note.Row();
    if (row == counted_row ||
        (note->type_ != TapNoteType_Tap &&
         note->type_ != TapNoteType_HoldHead) ||
        timing.IsFakeAtRow(row) || timing.IsWarpAtRow(row)) {
      continue;
    }
    while (measure + 1 < measures.size() && row >= measures[measure].end_row_) {
      ++measure;
    }
    if (!measures.empty()) {
      ++measures[measure].notes_;
      counted_row = row;
    }
  }
  return measures;
}
