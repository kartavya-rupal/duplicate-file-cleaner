#pragma once

#include "DuplicateFinder.h"

#include <cstdint>
#include <string>
#include <vector>

class AIAnalyzer
{
public:
    static std::string analyze(
        std::size_t files_scanned,
        std::uintmax_t total_bytes,
        const std::vector<DuplicateGroup> &groups);

private:
    static std::string human_size(std::uintmax_t bytes);
};