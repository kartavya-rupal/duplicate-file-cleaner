#include "DuplicateFinder.h"
#include "Hasher.h"

#include <algorithm>
#include <unordered_map>

std::vector<DuplicateGroup> DuplicateFinder::find_duplicates(const std::vector<FileInfo> &files) const
{
    std::unordered_map<std::uintmax_t, std::vector<FileInfo>> sizeGroups;

    for (const auto &file : files)
    {
        sizeGroups[file.size].push_back(file);
    }

    std::vector<DuplicateGroup> duplicateGroups;

    for (const auto &[size, sameSizeFiles] : sizeGroups)
    {
        if (sameSizeFiles.size() < 2)
        {
            continue;
        }

        std::unordered_map<std::string, std::vector<FileInfo>> hashGroups;

        for (const auto &file : sameSizeFiles)
        {
            std::string hash = FileHasher::hash_file(file.path);
            hashGroups[hash].push_back(file);
        }

        for (auto &[hash, sameHashFiles] : hashGroups)
        {
            if (sameHashFiles.size() < 2)
            {
                continue;
            }

            std::sort(sameHashFiles.begin(), sameHashFiles.end(),
                      [](const FileInfo &a, const FileInfo &b)
                      {
                          return a.path.string() < b.path.string();
                      });

            duplicateGroups.push_back(DuplicateGroup{
                hash,
                size,
                sameHashFiles});
        }
    }

    std::sort(duplicateGroups.begin(), duplicateGroups.end(),
              [](const DuplicateGroup &a, const DuplicateGroup &b)
              {
                  const auto wasteA = a.file_size * (a.files.size() - 1);
                  const auto wasteB = b.file_size * (b.files.size() - 1);

                  if (wasteA != wasteB)
                  {
                      return wasteA > wasteB;
                  }
                  return a.files.size() > b.files.size();
              });

    return duplicateGroups;
}