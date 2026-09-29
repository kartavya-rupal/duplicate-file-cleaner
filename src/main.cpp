#include "DuplicateFinder.h"
#include "FileScanner.h"
#include "Reporter.h"
#include "AIAnalyzer.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <sstream>
#include <limits>

namespace fs = std::filesystem;

static void print_usage(const char *exeName)
{
    std::cout << "Usage:\n";
    std::cout << "  " << exeName
              << " <folder_path> [--ai] [--delete] [--no-recursive]\n\n";

    std::cout << "Flags:\n";
    std::cout << "  --ai             Analyze scan results using Groq AI\n";
    std::cout << "  --delete         Ask for confirmation and delete duplicates\n";
    std::cout << "  --no-recursive   Scan only the top-level folder\n";
    std::cout << "  --help           Show this help message\n";
}

static std::tm local_time_from_time_t(std::time_t t)
{
    std::tm tm{};

#if defined(_WIN32) && defined(_MSC_VER)

    localtime_s(&tm, &t);

#elif defined(_WIN32)

    const std::tm *local_tm = std::localtime(&t);

    if (local_tm != nullptr)
    {
        tm = *local_tm;
    }

#else

    localtime_r(&t, &tm);

#endif

    return tm;
}

static std::string current_time_for_display()
{
    auto now =
        std::chrono::system_clock::now();

    std::time_t t =
        std::chrono::system_clock::to_time_t(now);

    std::tm tm =
        local_time_from_time_t(t);

    std::ostringstream oss;

    oss << std::put_time(
        &tm,
        "%Y-%m-%d %H:%M:%S");

    return oss.str();
}

static std::string current_time_for_filename()
{
    auto now =
        std::chrono::system_clock::now();

    std::time_t t =
        std::chrono::system_clock::to_time_t(now);

    std::tm tm =
        local_time_from_time_t(t);

    std::ostringstream oss;

    oss << std::put_time(
        &tm,
        "%Y-%m-%d_%H-%M-%S");

    return oss.str();
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        print_usage(argv[0]);
        return 1;
    }

    fs::path rootPath;

    bool recursive = true;
    bool deleteDuplicates = false;
    bool aiAnalysis = false;

    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];

        if (arg == "--help")
        {
            print_usage(argv[0]);
            return 0;
        }
        else if (arg == "--ai")
        {
            aiAnalysis = true;
        }
        else if (arg == "--delete")
        {
            deleteDuplicates = true;
        }
        else if (arg == "--no-recursive")
        {
            recursive = false;
        }
        else if (rootPath.empty())
        {
            rootPath = fs::path(arg);
        }
        else
        {
            std::cerr
                << "Unknown extra argument: "
                << arg
                << "\n";

            print_usage(argv[0]);

            return 1;
        }
    }

    if (rootPath.empty())
    {
        std::cerr
            << "Error: folder path is required.\n";

        print_usage(argv[0]);

        return 1;
    }

    try
    {
        auto runStart =
            std::chrono::steady_clock::now();

        std::string scanTimestamp =
            current_time_for_display();

        std::string fileTimestamp =
            current_time_for_filename();

        fs::path resultsDir =
            fs::current_path() / "results";

        fs::create_directories(resultsDir);

        fs::path reportPath =
            resultsDir /
            ("dupcleaner_report_" +
             fileTimestamp +
             ".txt");

        std::ofstream reportFile(reportPath);

        if (!reportFile.is_open())
        {
            std::cerr
                << "Error: unable to create report file at "
                << reportPath.string()
                << "\n";

            return 1;
        }

        auto progressCallback =
            [](std::size_t count)
        {
            std::cout
                << "\rScanning files... processed: "
                << count
                << std::flush;
        };

        // -----------------------------------------------------
        // EXISTING FILE SYSTEM WORK
        // -----------------------------------------------------

        FileScanner scanner;

        auto files =
            scanner.scan(
                rootPath,
                recursive,
                progressCallback);

        std::cout << "\n";

        std::uintmax_t totalBytes = 0;

        for (const auto &file : files)
        {
            totalBytes += file.size;
        }

        DuplicateFinder finder;

        auto duplicateGroups =
            finder.find_duplicates(files);

        auto runEnd =
            std::chrono::steady_clock::now();

        double elapsedSeconds =
            std::chrono::duration<double>(
                runEnd - runStart)
                .count();

        Reporter reporter;

        reporter.print_summary(
            std::cout,
            files.size(),
            totalBytes,
            duplicateGroups,
            scanTimestamp,
            elapsedSeconds);

        reporter.print_groups(
            std::cout,
            duplicateGroups);

        // -----------------------------------------------------
        // REPORT FILE
        // -----------------------------------------------------

        reportFile
            << "DupCleaner Report\n"
            << "=================\n";

        reportFile
            << "Root folder         : "
            << rootPath.string()
            << "\n";

        reportFile
            << "Scan time           : "
            << scanTimestamp
            << "\n";

        reportFile
            << "Recursive scan      : "
            << (recursive ? "Yes" : "No")
            << "\n";

        reportFile
            << "Report generated at : "
            << fileTimestamp
            << "\n";

        reporter.print_summary(
            reportFile,
            files.size(),
            totalBytes,
            duplicateGroups,
            scanTimestamp,
            elapsedSeconds);

        reporter.print_groups(
            reportFile,
            duplicateGroups);

        reportFile
            << "\nReport saved to: "
            << reportPath.string()
            << "\n";

        // -----------------------------------------------------
        // AI ANALYSIS
        //
        // IMPORTANT:
        // AI receives metadata only.
        // It cannot delete anything.
        // -----------------------------------------------------

        if (aiAnalysis)
        {
            std::cout
                << "\n==================== AI ANALYSIS ====================\n";

            reportFile
                << "\n==================== AI ANALYSIS ====================\n";

            try
            {
                std::string aiResult =
                    AIAnalyzer::analyze(
                        files.size(),
                        totalBytes,
                        duplicateGroups);

                std::cout
                    << aiResult
                    << "\n";

                reportFile
                    << aiResult
                    << "\n";
            }
            catch (const std::exception &ex)
            {
                std::cerr
                    << "\nAI analysis unavailable: "
                    << ex.what()
                    << "\n";

                reportFile
                    << "\nAI analysis unavailable: "
                    << ex.what()
                    << "\n";

                std::cout
                    << "Continuing without AI. "
                       "Core DupCleaner functionality is unaffected.\n";
            }

            std::cout
                << "=====================================================\n";

            reportFile
                << "\n=====================================================\n";
        }

        // -----------------------------------------------------
        // EXISTING DELETE LOGIC
        // -----------------------------------------------------

        if (deleteDuplicates && !duplicateGroups.empty())
        {
            std::cout
                << "\nType DELETE to remove duplicates "
                   "and keep the first file in each group: ";

            std::string confirm;

            std::getline(
                std::cin,
                confirm);

            if (confirm == "DELETE")
            {
                std::size_t deletedCount = 0;
                std::uintmax_t reclaimedBytes = 0;

                reportFile
                    << "\n================= DELETION LOG =================\n";

                for (const auto &group : duplicateGroups)
                {
                    for (std::size_t i = 1;
                         i < group.files.size();
                         ++i)
                    {
                        std::error_code ec;

                        const auto &filePath =
                            group.files[i].path;

                        if (fs::remove(filePath, ec))
                        {
                            ++deletedCount;

                            reclaimedBytes +=
                                group.files[i].size;

                            std::cout
                                << "Deleted: "
                                << filePath.string()
                                << "\n";

                            reportFile
                                << "Deleted: "
                                << filePath.string()
                                << "\n";
                        }
                        else
                        {
                            std::cerr
                                << "Failed to delete: "
                                << filePath.string()
                                << " | "
                                << ec.message()
                                << "\n";

                            reportFile
                                << "Failed to delete: "
                                << filePath.string()
                                << " | "
                                << ec.message()
                                << "\n";
                        }
                    }
                }

                std::cout
                    << "\nDeleted duplicate files : "
                    << deletedCount
                    << "\n";

                std::cout
                    << "Reclaimed space         : "
                    << reclaimedBytes
                    << " bytes\n";

                reportFile
                    << "\nDeleted duplicate files : "
                    << deletedCount
                    << "\n";

                reportFile
                    << "Reclaimed space         : "
                    << reclaimedBytes
                    << " bytes\n";
            }
            else
            {
                std::cout
                    << "Deletion cancelled.\n";

                reportFile
                    << "\nDeletion cancelled.\n";
            }
        }

        std::cout
            << "\nScan completed in "
            << std::fixed
            << std::setprecision(2)
            << elapsedSeconds
            << " seconds\n";

        std::cout
            << "Report saved to: "
            << reportPath.string()
            << "\n";

        return 0;
    }
    catch (const std::exception &ex)
    {
        std::cerr
            << "Error: "
            << ex.what()
            << "\n";

        return 1;
    }
}