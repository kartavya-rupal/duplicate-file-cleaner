#pragma once

#include <filesystem>
#include <string>

using namespace std;

class FileHasher
{
public:
    static string hash_file(const filesystem::path &path);
};