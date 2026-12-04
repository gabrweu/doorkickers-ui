// Reading and writing our config files (settings.ini, loadouts.ini) in GetConfigDir().
#pragma once

#include <string>

namespace files {

enum class ReadResult {
    Ok,
    Missing, // no such file (first run): fine to write one
    Failed,  // there, but couldn't be read (locked, no access): don't write over it
};

// Reads a whole file into text.
ReadResult Read(const std::wstring& path, std::string& text);
// Writes text to path.tmp, then moves it over path, so a failed or interrupted write never leaves a half-written file.
// False (path untouched) if any step failed.
bool WriteAtomic(const std::wstring& path, const std::string& text);

} // namespace files
