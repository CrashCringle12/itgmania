#ifndef SONG_CACHE_BINARY_H
#define SONG_CACHE_BINARY_H

#include <string>

class Song;

/**
 * @brief Binary song cache.
 *
 * The file layout is a fixed-order serialization. Per-measure arrays contain
 * musical bars; their boundaries are reconstructed from cached timing data.
 * Changes to analysis semantics require incrementing FILE_CACHE_VERSION.
 *
 * On ReadResult::kInvalid (e.g. corrupt file), the song may be left in an
 * unspecified state, so the caller must Reset() it. On ReadResult::kNotFound,
 * the song is not modified.
 *
 * Read() runs Song::TidyUpData(true) by default. Pass tidy_up_data=false to
 * load the serialized data without that normalization.
 */
namespace SongCacheBinary {

enum class ReadResult {
  kLoaded,
  kNotFound,
  kInvalid,
};

bool Write(const Song& song, const std::string& path);
ReadResult Read(Song& song, const std::string& path, bool tidy_up_data = true);

}  // namespace SongCacheBinary

#endif
