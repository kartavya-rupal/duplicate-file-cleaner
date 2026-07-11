#include "Reporter.h"

#include <iomanip>
#include <iostream>
#include <sstream>

std::string Reporter::human_size(std::uintmax_t bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    double size = static_cast<double>(bytes);
    int unitIndex = 0;

    while (size >= 1024.0 && unitIndex < 4)
    {
        size /= 1024.0;
        ++unitIndex;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << size << " " << units[unitIndex];
    return oss.str();
}

void Reporter::print_summary(std::ostream &out,
                             std::size_t files_scanned,
                             std::uintmax_t total_bytes,
                             const std::vector<DuplicateGroup> &groups,
                             const std::string &scan_time,
                             double elapsed_seconds) const
{
    std::uintmax_t wastedBytes = 0;
    std::size_t duplicateFiles = 0;

    for (const auto &group : groups)
    {
        duplicateFiles += group.files.size() - 1;
        wastedBytes += group.file_size * (group.files.size() - 1);
    }

    out << "\n==================== SCAN SUMMARY ====================\n";
    out << "Scan time           : " << scan_time << "\n";
    out << "Files scanned       : " << files_scanned << "\n";
    out << "Total size scanned   : " << human_size(total_bytes) << "\n";
    out << "Duplicate groups     : " << groups.size() << "\n";
    out << "Duplicate files      : " << duplicateFiles << "\n";
    out << "Wasted space         : " << human_size(wastedBytes) << "\n";
    out << "Completed in         : " << std::fixed << std::setprecision(2)
        << elapsed_seconds << " seconds\n";
    out << "======================================================\n";
}

void Reporter::print_groups(std::ostream &out,
                            const std::vector<DuplicateGroup> &groups) const
{
    if (groups.empty())
    {
        out << "\nNo duplicate files found.\n";
        return;
    }

    out << "\n================= DUPLICATE DETAILS =================\n";

    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        const auto &group = groups[i];
        const auto wasted = group.file_size * (group.files.size() - 1);

        out << "\nGroup " << (i + 1) << "\n";
        out << "Hash         : " << group.hash << "\n";
        out << "File size    : " << human_size(group.file_size) << "\n";
        out << "Count        : " << group.files.size() << "\n";
        out << "Wasted space : " << human_size(wasted) << "\n";

        for (std::size_t j = 0; j < group.files.size(); ++j)
        {
            out << "  [" << (j == 0 ? "KEEP" : "DUP ") << "] "
                << group.files[j].path.string() << "\n";
        }
    }

    out << "\n======================================================\n";
}