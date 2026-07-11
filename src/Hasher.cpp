#include "Hasher.h"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <cstdint>

namespace fs = std::filesystem;

namespace
{
    constexpr std::uint64_t FNV_OFFSET_BASIS = 14695981039346656037ULL;
    constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;

    std::string to_hex(std::uint64_t value)
    {
        std::ostringstream oss;
        oss << std::hex << std::setw(16) << std::setfill('0') << value;
        return oss.str();
    }
}

std::string FileHasher::hash_file(const fs::path &path)
{
    std::ifstream file(path, std::ios::binary);

    if (!file.is_open())
    {
        throw std::runtime_error("Unable to open file: " + path.string());
    }

    std::uint64_t hash = FNV_OFFSET_BASIS;
    std::vector<char> buffer(1024 * 1024); // 1 MB chunk

    while (file)
    {
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        std::streamsize bytesRead = file.gcount();

        for (std::streamsize i = 0; i < bytesRead; ++i)
        {
            hash ^= static_cast<unsigned char>(buffer[static_cast<std::size_t>(i)]);
            hash *= FNV_PRIME;
        }
    }

    if (file.bad())
    {
        throw std::runtime_error("Error reading file: " + path.string());
    }

    return to_hex(hash);
}