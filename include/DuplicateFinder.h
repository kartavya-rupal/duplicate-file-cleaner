#pragma once

#include "FileScanner.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace std;

struct DuplicateGroup
{
    string hash;
    uintmax_t file_size = 0;
    vector<FileInfo> files;
};

class DuplicateFinder
{
public:
    vector<DuplicateGroup> find_duplicates(const vector<FileInfo> &files) const;
};