#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>
#include <functional>

using namespace std;

struct FileInfo
{
    filesystem::path path;
    uintmax_t size = 0;
};

class FileScanner
{
public:
    using ProgressCallback = function<void(size_t)>;
    vector<FileInfo> scan(const filesystem::path &root, bool recursive = true, ProgressCallback progress = nullptr) const;
};