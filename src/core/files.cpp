#include "core/files.h"

#include <cerrno>
#include <cstdio>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace files {

ReadResult Read(const std::wstring& path, std::string& text)
{
    text.clear();
    if (path.empty())
        return ReadResult::Failed;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f)
        return errno == ENOENT ? ReadResult::Missing : ReadResult::Failed;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;)
        text.append(buf, n);
    bool ok = !ferror(f);
    fclose(f);
    return ok ? ReadResult::Ok : ReadResult::Failed;
}

bool WriteAtomic(const std::wstring& path, const std::string& text)
{
    if (path.empty())
        return false;
    std::wstring tmp = path + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    if (!f)
        return false;
    bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    ok = fclose(f) == 0 && ok;
    if (ok)
        ok = MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok)
        DeleteFileW(tmp.c_str());
    return ok;
}

} // namespace files
