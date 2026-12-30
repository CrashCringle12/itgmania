#include <gtest/gtest.h>

#include "LuaManager.h"
#include "MeasureInfo.h"
#include "NoteTypes.h"
#include "NotesLoaderSM.h"
#include "PlayerOptions.h"
#include "Steps.h"
#include "StreamBreakdown.h"
#include "TimingData.h"
#include "TimingSegments.h"

namespace {

constexpr float kEpsilon = 1e-4f;

void AddBpm(TimingData& td, float beat, float bpm) {
  td.AddSegment(BPMSegment(BeatToNoteRow(beat), bpm));
}

void AddStop(TimingData& td, float beat, float seconds) {
  td.AddSegment(StopSegment(BeatToNoteRow(beat), seconds));
}

void AddDelay(TimingData& td, float beat, float seconds) {
  td.AddSegment(DelaySegment(BeatToNoteRow(beat), seconds));
}

void AddWarp(TimingData& td, float beat, float length) {
  td.AddSegment(WarpSegment(BeatToNoteRow(beat), length));
}

void ExpectBeat(TimingData& td, float time, float beat) {
  EXPECT_NEAR(td.GetBeatFromElapsedTimeNoOffset(time), beat, kEpsilon)
      << "time " << time;
}

void ExpectTime(TimingData& td, float beat, float time) {
  EXPECT_NEAR(td.GetElapsedTimeFromBeatNoOffset(beat), time, kEpsilon)
      << "beat " << beat;
}

struct TimeBeatCase {
  float time_;
  float beat_;
};

struct BeatTimeCase {
  float beat_;
  float time_;
};

}  // namespace

TEST(TimingDataTest, ConstantBpm) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));

  ExpectBeat(td, 60.0f, 120.0f);
  ExpectBeat(td, -60.0f, -120.0f);
  ExpectBeat(td, 100000.0f, 200000.0f);
  ExpectBeat(td, -100000.0f, -200000.0f);

  ExpectTime(td, 60.0f, 30.0f);
  ExpectTime(td, -60.0f, -30.0f);
  ExpectTime(td, 100000.0f, 50000.0f);
  ExpectTime(td, -100000.0f, -50000.0f);

  EXPECT_FLOAT_EQ(td.GetBPMAtBeat(0.0f), 120.0f);
  EXPECT_FLOAT_EQ(td.GetBPMAtBeat(100000.0f), 120.0f);
}

TEST(TimingDataTest, BpmChange) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));
  AddBpm(td, 10.0f, 60.0f);

  EXPECT_FLOAT_EQ(td.GetBPMAtBeat(9.9f), 120.0f);
  EXPECT_FLOAT_EQ(td.GetBPMAtBeat(10.0f), 60.0f);

  ExpectBeat(td, 4.0f, 8.0f);
  ExpectBeat(td, 5.0f, 10.0f);
  ExpectBeat(td, 5.5f, 10.5f);

  ExpectTime(td, 9.0f, 4.5f);
  ExpectTime(td, 10.0f, 5.0f);
  ExpectTime(td, 11.0f, 6.0f);
}

TEST(TimingDataTest, Stops) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));
  AddBpm(td, 10.0f, 60.0f);
  AddStop(td, 5.0f, 2.0f);
  AddStop(td, 15.0f, 5.0f);

  const TimeBeatCase timeToBeat[] = {
      {1.0f, 2.0f},   {2.5f, 5.0f},   {3.0f, 5.0f},   {4.5f, 5.0f},
      {5.0f, 6.0f},   {7.0f, 10.0f},  {8.0f, 11.0f},  {12.0f, 15.0f},
      {14.0f, 15.0f}, {17.0f, 15.0f}, {18.0f, 16.0f},
  };
  for (const TimeBeatCase& c : timeToBeat) {
    SCOPED_TRACE(c.time_);
    ExpectBeat(td, c.time_, c.beat_);
  }

  const BeatTimeCase beatToTime[] = {
      {1.0f, 0.5f},  {2.0f, 1.0f},  {5.0f, 2.5f},   {6.0f, 5.0f},
      {10.0f, 7.0f}, {12.0f, 9.0f}, {15.0f, 12.0f}, {16.0f, 18.0f},
  };
  for (const BeatTimeCase& c : beatToTime) {
    SCOPED_TRACE(c.beat_);
    ExpectTime(td, c.beat_, c.time_);
  }

  TimingData::GetBeatArgs args;
  args.elapsed_time_ = 3.0f;
  td.GetBeatAndBPSFromElapsedTimeNoOffset(args);
  EXPECT_FLOAT_EQ(args.beat_, 5.0f);
  EXPECT_FLOAT_EQ(args.bps_out_, 2.0f);
  EXPECT_TRUE(args.freeze_out_);
  EXPECT_FALSE(args.delay_out_);
}

TEST(TimingDataTest, StopAtBeatZero) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));
  AddStop(td, 0.0f, 1.0f);

  ExpectBeat(td, -1.0f, -2.0f);
  ExpectBeat(td, 0.0f, 0.0f);
  ExpectBeat(td, 0.5f, 0.0f);
  ExpectBeat(td, 1.0f, 0.0f);
  ExpectBeat(td, 2.0f, 2.0f);

  ExpectTime(td, -1.0f, -0.5f);
  ExpectTime(td, 0.0f, 0.0f);
  ExpectTime(td, 1.0f, 1.5f);
  ExpectTime(td, 2.0f, 2.0f);

  TimingData::GetBeatArgs args;
  args.elapsed_time_ = 0.5f;
  td.GetBeatAndBPSFromElapsedTimeNoOffset(args);
  EXPECT_FLOAT_EQ(args.beat_, 0.0f);
  EXPECT_TRUE(args.freeze_out_);
  EXPECT_FALSE(args.delay_out_);
}

TEST(TimingDataTest, DelayAndStopOnSameRow) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));
  AddDelay(td, 5.0f, 1.0f);
  AddStop(td, 5.0f, 2.0f);

  ExpectBeat(td, 2.0f, 4.0f);
  ExpectBeat(td, 2.5f, 5.0f);
  ExpectBeat(td, 3.0f, 5.0f);
  ExpectBeat(td, 3.5f, 5.0f);
  ExpectBeat(td, 4.0f, 5.0f);
  ExpectBeat(td, 5.5f, 5.0f);
  ExpectBeat(td, 6.0f, 6.0f);

  ExpectTime(td, 4.0f, 2.0f);
  ExpectTime(td, 5.0f, 3.5f);
  ExpectTime(td, 6.0f, 6.0f);

  TimingData::GetBeatArgs delayArgs;
  delayArgs.elapsed_time_ = 3.0f;
  td.GetBeatAndBPSFromElapsedTimeNoOffset(delayArgs);
  EXPECT_FLOAT_EQ(delayArgs.beat_, 5.0f);
  EXPECT_FALSE(delayArgs.freeze_out_);
  EXPECT_TRUE(delayArgs.delay_out_);

  TimingData::GetBeatArgs stopArgs;
  stopArgs.elapsed_time_ = 4.0f;
  td.GetBeatAndBPSFromElapsedTimeNoOffset(stopArgs);
  EXPECT_FLOAT_EQ(stopArgs.beat_, 5.0f);
  EXPECT_TRUE(stopArgs.freeze_out_);
  EXPECT_FALSE(stopArgs.delay_out_);
}

TEST(TimingDataTest, Warps) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));
  AddWarp(td, 2.0f, 2.0f);

  ExpectBeat(td, 0.5f, 1.0f);
  ExpectBeat(td, 0.75f, 1.5f);
  ExpectBeat(td, 1.0f, 4.0f);
  ExpectBeat(td, 1.25f, 4.5f);
  ExpectBeat(td, 1.5f, 5.0f);

  ExpectTime(td, 1.0f, 0.5f);
  ExpectTime(td, 1.5f, 0.75f);
  ExpectTime(td, 2.0f, 1.0f);
  ExpectTime(td, 3.0f, 1.0f);
  ExpectTime(td, 4.0f, 1.0f);
  ExpectTime(td, 5.0f, 1.5f);
  ExpectTime(td, 6.0f, 2.0f);

  TimingData::GetBeatArgs args;
  args.elapsed_time_ = 1.25f;
  td.GetBeatAndBPSFromElapsedTimeNoOffset(args);
  EXPECT_FLOAT_EQ(args.beat_, 4.5f);
  EXPECT_EQ(args.warp_begin_out_, BeatToNoteRow(2.0f));
  EXPECT_FLOAT_EQ(args.warp_dest_out_, 4.0f);
}

TEST(TimingDataTest, LookupInvalidation) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120.0f));

  ExpectBeat(td, 6.0f, 12.0f);

  AddBpm(td, 10.0f, 60.0f);

  ExpectBeat(td, 6.0f, 11.0f);
  ExpectTime(td, 11.0f, 6.0f);
  ExpectBeat(td, 6.0f, 11.0f);
}

TEST(TimingDataTest, BeatZeroOffset) {
  TimingData td(0.5f);
  td.AddSegment(BPMSegment(0, 120.0f));

  ExpectTime(td, 0.0f, -0.5f);
  ExpectTime(td, 1.0f, 0.0f);
  ExpectTime(td, 2.0f, 0.5f);

  ExpectBeat(td, -0.5f, 0.0f);
  ExpectBeat(td, 0.0f, 1.0f);
  ExpectBeat(td, 0.5f, 2.0f);
}

TEST(TimingDataTest, MusicalMeasureNavigation) {
  TimingData td;
  td.AddSegment(TimeSignatureSegment(0, 4, 4));
  // A change partway through a 4/4 measure begins a new 6/8 measure.
  td.AddSegment(TimeSignatureSegment(BeatToNoteRow(5), 6, 8));
  td.AddSegment(TimeSignatureSegment(BeatToNoteRow(12), 7, 8));
  const float next[][2] = {{0, 4},    {3, 4},  {4, 5},   {5, 8},
                           {7.5f, 8}, {8, 11}, {11, 12}, {12, 15.5f}};
  for (const auto& c : next) {
    EXPECT_EQ(td.GetNextMeasureRow(BeatToNoteRow(c[0])), BeatToNoteRow(c[1]));
  }
  const float previous[][2] = {{0, 0}, {4, 0},  {5, 4},   {5.5f, 5},
                               {8, 5}, {11, 8}, {12, 11}, {15.5f, 12}};
  for (const auto& c : previous) {
    EXPECT_EQ(
        td.GetPreviousMeasureRow(BeatToNoteRow(c[0])), BeatToNoteRow(c[1]));
  }
}

TEST(TimingDataTest, TimeSignatureBeatBarPositions) {
  for (int denominator : {2, 4, 8, 16, 32, 64}) {
    TimeSignatureSegment signature(BeatToNoteRow(5), 6, denominator);
    EXPECT_EQ(
        signature.GetSubdivisionRow(24),
        signature.GetRow() + signature.GetNoteRowsPerMeasure());
    EXPECT_EQ(
        signature.GetSubdivisionRow(4),
        signature.GetRow() + ROWS_PER_BEAT * 4 / denominator);
  }
  TimeSignatureSegment six_eight(0, 6, 8);
  EXPECT_EQ(six_eight.GetSubdivisionRow(4), BeatToNoteRow(0.5f));
  EXPECT_EQ(six_eight.GetSubdivisionRow(24), BeatToNoteRow(3));
}

TEST(TimingDataTest, TimeSignaturesDoNotChangeNoteTimes) {
  TimingData td;
  td.AddSegment(BPMSegment(0, 120));
  td.AddSegment(TimeSignatureSegment(0, 4, 4));
  td.AddSegment(TimeSignatureSegment(BeatToNoteRow(5), 6, 8));
  ExpectTime(td, 8, 4);
  ExpectBeat(td, 4, 8);
}

TEST(TimingDataTest, MusicalMeasureStreamDensity) {
  TimingData timing;
  timing.AddSegment(BPMSegment(0, 120));
  timing.AddSegment(TimeSignatureSegment(0, 6, 8));
  NoteData notes;
  notes.SetNumTracks(4);
  // Four bars of sixteenth stream in 6/8: twelve note rows per bar.
  for (int row = 0; row < BeatToNoteRow(12); row += ROWS_PER_BEAT / 4) {
    notes.SetTapNote(0, row, TAP_ORIGINAL_TAP);
    // Jumps count as one row, not two steps.
    notes.SetTapNote(1, row, TAP_ORIGINAL_TAP);
  }
  const auto measures = CalculateMusicalMeasures(notes, timing);
  ASSERT_EQ(measures.size(), 4u);
  std::vector<int> densities;
  for (const auto& measure : measures) {
    EXPECT_EQ(measure.notes_, 12);
    EXPECT_EQ(measure.end_row_ - measure.start_row_, BeatToNoteRow(3));
    EXPECT_FLOAT_EQ(measure.GetDensity(), 16);
    densities.push_back(static_cast<int>(measure.GetDensity()));
  }
  const auto breakdown = StreamBreakdown::Calculate(densities);
  EXPECT_EQ(breakdown.total_stream_measures_, 4);
  EXPECT_EQ(breakdown.texts_[0], "4");
}

TEST(TimingDataTest, MusicalMeasuresPartialBarsAndExcludedNotes) {
  TimingData timing;
  timing.AddSegment(BPMSegment(0, 120));
  timing.AddSegment(TimeSignatureSegment(0, 4, 4));
  timing.AddSegment(TimeSignatureSegment(BeatToNoteRow(5), 7, 8));
  timing.AddSegment(FakeSegment(BeatToNoteRow(6), 0.5f));
  timing.AddSegment(WarpSegment(BeatToNoteRow(7), 0.5f));
  NoteData notes;
  notes.SetNumTracks(4);
  for (float beat : {0.f, 4.f, 5.f, 6.f, 7.f, 8.5f}) {
    notes.SetTapNote(0, BeatToNoteRow(beat), TAP_ORIGINAL_TAP);
  }
  const auto measures = CalculateMusicalMeasures(notes, timing);
  ASSERT_EQ(measures.size(), 4u);
  EXPECT_EQ(measures[1].start_row_, BeatToNoteRow(4));
  EXPECT_EQ(measures[1].end_row_, BeatToNoteRow(5));
  EXPECT_EQ(measures[2].end_row_, BeatToNoteRow(8.5f));
  EXPECT_EQ(measures[2].notes_, 1);
  EXPECT_EQ(measures[3].notes_, 1);
}

TEST(TimingDataTest, MusicalMeasuresRetainFourFourBuckets) {
  TimingData timing;
  timing.AddSegment(BPMSegment(0, 120));
  timing.AddSegment(TimeSignatureSegment(0, 4, 4));
  NoteData notes;
  notes.SetNumTracks(4);
  for (int row = 0; row < BeatToNoteRow(16); row += ROWS_PER_BEAT / 4) {
    if (row >= BeatToNoteRow(8) && row < BeatToNoteRow(12)) {
      continue;
    }
    if (row >= BeatToNoteRow(4) && row < BeatToNoteRow(8) &&
        row % (ROWS_PER_BEAT / 2) != 0) {
      continue;
    }
    notes.SetTapNote(0, row, TAP_ORIGINAL_TAP);
  }
  const auto musical = CalculateMusicalMeasures(notes, timing);
  ASSERT_EQ(musical.size(), 4u);
  const int expected[] = {16, 8, 0, 16};
  MeasureInfo canonical;
  MeasureInfo::CalculateMeasureInfo(notes, &timing, canonical);
  EXPECT_EQ(canonical.notes_per_measure_, (std::vector<int>{16, 8, 0, 16}));
  EXPECT_EQ(canonical.nps_per_measure_, (std::vector<float>{8, 4, 0, 8}));
  for (size_t i = 0; i < musical.size(); ++i) {
    EXPECT_EQ(musical[i].start_row_, BeatToNoteRow(i * 4));
    EXPECT_FLOAT_EQ(musical[i].GetDensity(), expected[i]);
  }
}

TEST(TimingDataTest, MusicalMeasureLuaApi) {
  Steps steps(nullptr);
  steps.steps_type_ = StepsType_dance_single;
  steps.timing_.AddSegment(BPMSegment(0, 120));
  steps.timing_.AddSegment(TimeSignatureSegment(0, 6, 8));
  NoteData notes;
  notes.SetNumTracks(4);
  for (int row = 0; row < BeatToNoteRow(12); row += ROWS_PER_BEAT / 4) {
    notes.SetTapNote(0, row, TAP_ORIGINAL_TAP);
  }
  steps.SetNoteData(notes);
  Lua* L = LUA->Get();
  const int top = lua_gettop(L);
  steps.PushSelf(L);
  lua_setglobal(L, "musical_test_steps");
  const int result = luaL_dostring(
      L,
      "local d = musical_test_steps:GetMusicalMeasureData(); "
      "assert(#d.Starts == 4 and d.Starts[2] == 3 and d.Ends[4] == 12); "
      "assert(d.Densities[1] == 16 and d.Breakdown.TotalStream == 4); "
      "assert(d.Breakdown.Texts[1] == '4')");
  EXPECT_EQ(result, 0) << (result ? lua_tostring(L, -1) : "");
  lua_pushnil(L);
  lua_setglobal(L, "musical_test_steps");
  lua_settop(L, top);
  LUA->Release(L);
}

TEST(TimingDataTest, CanonicalMeasureAnalysisUsesTimeSignatures) {
  TimingData timing;
  timing.AddSegment(BPMSegment(0, 120));
  timing.AddSegment(TimeSignatureSegment(0, 6, 8));
  NoteData notes;
  notes.SetNumTracks(4);
  for (int row = 0; row < BeatToNoteRow(12); row += ROWS_PER_BEAT / 4) {
    notes.SetTapNote(0, row, TAP_ORIGINAL_TAP);
  }
  MeasureInfo info;
  MeasureInfo::CalculateMeasureInfo(notes, &timing, info);
  EXPECT_EQ(info.measure_count_, 4);
  EXPECT_EQ(info.notes_per_measure_, (std::vector<int>{12, 12, 12, 12}));
  EXPECT_EQ(
      info.stream_density_per_measure_, (std::vector<int>{16, 16, 16, 16}));
  EXPECT_EQ(info.nps_per_measure_, (std::vector<float>{8, 8, 8, 8}));
  EXPECT_FLOAT_EQ(info.peak_nps_, 8);
}

TEST(TimingDataTest, RepeatedSignaturesResetDownbeats) {
  TimingData timing;
  timing.AddSegment(TimeSignatureSegment(0, 4, 4));
  timing.AddSegment(TimeSignatureSegment(160, 4, 4));
  timing.AddSegment(TimeSignatureSegment(16, 4, 4));
  timing.AddSegment(TimeSignatureSegment(16, 4, 4));
  ASSERT_EQ(timing.GetTimingSegments(SEGMENT_TIME_SIG).size(), 3u);
  EXPECT_EQ(timing.GetNextMeasureRow(0), 16);
  EXPECT_EQ(timing.GetNextMeasureRow(16), 160);
  EXPECT_EQ(timing.GetNextMeasureRow(160), 352);
  EXPECT_EQ(timing.GetPreviousMeasureRow(160), 16);
  int measure, beat, remainder;
  timing.NoteRowToMeasureAndBeat(160, measure, beat, remainder);
  EXPECT_EQ(measure, 2);
  EXPECT_EQ(beat, 0);
  EXPECT_EQ(remainder, 0);

  SMLoader loader;
  TimingData loaded;
  loader.ProcessTimeSignatures(
      loaded, join(",", timing.ToVectorString(SEGMENT_TIME_SIG, 6)));
  ASSERT_EQ(loaded.GetTimingSegments(SEGMENT_TIME_SIG).size(), 3u);
  EXPECT_EQ(loaded.GetNextMeasureRow(16), 160);
  TimingData copied;
  timing.CopyRange(0, 200, SEGMENT_TIME_SIG, 0, copied);
  EXPECT_EQ(copied.GetTimingSegments(SEGMENT_TIME_SIG).size(), 3u);
  loaded.ClearRange(160, 160, SEGMENT_TIME_SIG);
  EXPECT_EQ(loaded.GetNextMeasureRow(16), 208);
  loaded.ClearRange(0, 0, SEGMENT_TIME_SIG);
  EXPECT_EQ(loaded.GetTimeSignatureSegmentAtRow(0)->GetRow(), 0);
}

TEST(TimingDataTest, MeterRelativeNoteColors) {
  TimingData timing;
  timing.AddSegment(TimeSignatureSegment(0, 4, 4));
  timing.AddSegment(TimeSignatureSegment(16, 4, 4));
  EXPECT_EQ(GetNoteType(16), NOTE_TYPE_12TH);
  EXPECT_EQ(timing.GetNoteTypeAtRow(16), NOTE_TYPE_4TH);
  EXPECT_EQ(timing.GetNoteTypeAtRow(40), NOTE_TYPE_8TH);
  EXPECT_EQ(timing.GetNoteTypeAtRow(28), NOTE_TYPE_16TH);
  timing.AddSegment(TimeSignatureSegment(160, 6, 8));
  EXPECT_EQ(timing.GetNoteTypeAtRow(160), NOTE_TYPE_4TH);
  EXPECT_EQ(timing.GetNoteTypeAtRow(184), NOTE_TYPE_4TH);
  EXPECT_EQ(timing.GetNoteTypeAtRow(172), NOTE_TYPE_8TH);
  timing.AddSegment(TimeSignatureSegment(304, 7, 8));
  EXPECT_EQ(timing.GetNoteTypeAtRow(304), NOTE_TYPE_4TH);
  timing.AddSegment(TimeSignatureSegment(400, 2, 2));
  EXPECT_EQ(timing.GetNoteTypeAtRow(401), NOTE_TYPE_192ND);
  EXPECT_EQ(timing.GetNoteTypeAtRow(448), NOTE_TYPE_8TH);
}

TEST(TimingDataTest, MeterColorOptionExportsAndCopies) {
  PlayerOptions original;
  EXPECT_FALSE(original.time_signature_note_coloring_);
  original.time_signature_note_coloring_ = true;
  PlayerOptions copied(original);
  EXPECT_TRUE(copied.time_signature_note_coloring_);
  EXPECT_NE(
      original.GetSavedPrefsString().find("TimeSignatureNoteColoring"),
      std::string::npos);
  Lua* L = LUA->Get();
  const int top = lua_gettop(L);
  original.PushSelf(L);
  lua_setglobal(L, "meter_color_options");
  const int result = luaL_dostring(
      L,
      "assert(meter_color_options:TimeSignatureNoteColoring()); "
      "meter_color_options:TimeSignatureNoteColoring(false); "
      "assert(not meter_color_options:TimeSignatureNoteColoring())");
  EXPECT_EQ(result, 0) << (result ? lua_tostring(L, -1) : "");
  lua_pushnil(L);
  lua_setglobal(L, "meter_color_options");
  lua_settop(L, top);
  LUA->Release(L);
  EXPECT_FALSE(original.time_signature_note_coloring_);
  EXPECT_NE(copied, original);
  EXPECT_EQ(
      original.GetSavedPrefsString().find("TimeSignatureNoteColoring"),
      std::string::npos);
}
