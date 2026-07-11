#include "FileScanner.h"

#include <filesystem>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

std::vector<FileInfo> FileScanner::scan(const fs::path &root, bool recursive, ProgressCallback progress) const
{
    if (!fs::exists(root))
    {
        throw std::runtime_error("Path does not exist: " + root.string());
    }

    if (!fs::is_directory(root))
    {
        throw std::runtime_error("Path is not a directory: " + root.string());
    }

    std::vector<FileInfo> files;
    std::error_code ec;
    std::size_t scannedCount = 0;

    if (recursive)
    {
        fs::recursive_directory_iterator it(
            root,
            fs::directory_options::skip_permission_denied,
            ec);

        fs::recursive_directory_iterator end;
        for (; it != end; ++it)
        {
            const auto &entry = *it;

            if (!entry.is_regular_file(ec) || ec)
            {
                ec.clear();
                continue;
            }

            auto size = fs::file_size(entry.path(), ec);
            if (ec)
            {
                ec.clear();
                continue;
            }

            files.push_back(FileInfo{entry.path(), size});
            ++scannedCount;

            if (progress && scannedCount % 25 == 0)
            {
                progress(scannedCount);
            }
        }
    }
    else
    {
        fs::directory_iterator it(
            root,
            fs::directory_options::skip_permission_denied,
            ec);

        fs::directory_iterator end;
        for (; it != end; ++it)
        {
            const auto &entry = *it;

            if (!entry.is_regular_file(ec) || ec)
            {
                ec.clear();
                continue;
            }

            auto size = fs::file_size(entry.path(), ec);
            if (ec)
            {
                ec.clear();
                continue;
            }

            files.push_back(FileInfo{entry.path(), size});
            ++scannedCount;

            if (progress && scannedCount % 25 == 0)
            {
                progress(scannedCount);
            }
        }
    }

    if (progress)
    {
        progress(scannedCount);
    }

    return files;
}