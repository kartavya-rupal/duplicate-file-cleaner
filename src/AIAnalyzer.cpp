#include "AIAnalyzer.h"

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>

namespace
{
    constexpr const char *GROQ_MODEL = "openai/gpt-oss-20b";

    std::string json_escape(const std::string &input)
    {
        std::ostringstream out;

        for (unsigned char c : input)
        {
            switch (c)
            {
            case '\"':
                out << "\\\"";
                break;

            case '\\':
                out << "\\\\";
                break;

            case '\b':
                out << "\\b";
                break;

            case '\f':
                out << "\\f";
                break;

            case '\n':
                out << "\\n";
                break;

            case '\r':
                out << "\\r";
                break;

            case '\t':
                out << "\\t";
                break;

            default:
                if (c < 0x20)
                {
                    const char *hex = "0123456789abcdef";

                    out << "\\u00"
                        << hex[(c >> 4) & 0x0F]
                        << hex[c & 0x0F];
                }
                else
                {
                    out << static_cast<char>(c);
                }
            }
        }

        return out.str();
    }

    std::string extract_json_string(
        const std::string &json,
        const std::string &key)
    {
        const std::string searchKey = "\"" + key + "\"";

        std::size_t keyPos = json.find(searchKey);

        if (keyPos == std::string::npos)
        {
            throw std::runtime_error(
                "Could not find '" + key + "' in Groq response.");
        }

        std::size_t colonPos =
            json.find(':', keyPos + searchKey.size());

        if (colonPos == std::string::npos)
        {
            throw std::runtime_error(
                "Invalid JSON response from Groq.");
        }

        std::size_t start = colonPos + 1;

        while (start < json.size() &&
               (json[start] == ' ' ||
                json[start] == '\t' ||
                json[start] == '\n' ||
                json[start] == '\r'))
        {
            ++start;
        }

        if (start >= json.size() || json[start] != '"')
        {
            throw std::runtime_error(
                "Invalid JSON response: expected string.");
        }

        ++start;

        std::string result;

        for (std::size_t i = start; i < json.size(); ++i)
        {
            char c = json[i];

            if (c == '"')
            {
                return result;
            }

            if (c != '\\')
            {
                result += c;
                continue;
            }

            ++i;

            if (i >= json.size())
            {
                break;
            }

            switch (json[i])
            {
            case '"':
                result += '"';
                break;

            case '\\':
                result += '\\';
                break;

            case '/':
                result += '/';
                break;

            case 'n':
                result += '\n';
                break;

            case 'r':
                result += '\r';
                break;

            case 't':
                result += '\t';
                break;

            case 'b':
                result += '\b';
                break;

            case 'f':
                result += '\f';
                break;

            default:
                result += json[i];
                break;
            }
        }

        throw std::runtime_error(
            "Invalid JSON response: unterminated string.");
    }

    std::string run_powershell_request(
        const std::string &apiKey,
        const std::string &requestBody)
    {
        /*
            Uses PowerShell's built-in Invoke-RestMethod so the project
            does not require libcurl, WinHTTP, or another HTTP library.
        */

        const char *tempPathEnv = std::getenv("TEMP");

        if (!tempPathEnv)
        {
            throw std::runtime_error(
                "TEMP environment variable is not available.");
        }

        const std::string tempDir = tempPathEnv;

        const std::string requestFile =
            tempDir + "\\dupcleaner_groq_request.json";

        const std::string responseFile =
            tempDir + "\\dupcleaner_groq_response.json";

        const std::string scriptFile =
            tempDir + "\\dupcleaner_groq_request.ps1";

        {
            std::ofstream file(
                requestFile,
                std::ios::binary);

            if (!file)
            {
                throw std::runtime_error(
                    "Unable to create temporary Groq request file.");
            }

            file << requestBody;
        }

        {
            std::ofstream script(
                scriptFile,
                std::ios::binary);

            if (!script)
            {
                std::remove(requestFile.c_str());

                throw std::runtime_error(
                    "Unable to create temporary PowerShell script.");
            }

            script
                << "$ErrorActionPreference = 'Stop'\n"
                << "$headers = @{ Authorization = 'Bearer "
                << apiKey
                << "' }\n"
                << "$body = Get-Content -Raw -Encoding UTF8 '"
                << requestFile
                << "'\n"
                << "$response = Invoke-RestMethod "
                << "-Uri 'https://api.groq.com/openai/v1/chat/completions' "
                << "-Method Post "
                << "-Headers $headers "
                << "-ContentType 'application/json' "
                << "-Body $body\n"
                << "$response | ConvertTo-Json -Depth 20 | "
                << "Set-Content -Encoding UTF8 '"
                << responseFile
                << "'\n";
        }

        const std::string command =
            "powershell.exe -NoProfile -ExecutionPolicy Bypass "
            "-File \"" +
            scriptFile +
            "\"";

        const int result =
            std::system(command.c_str());

        if (result != 0)
        {
            std::remove(requestFile.c_str());
            std::remove(responseFile.c_str());
            std::remove(scriptFile.c_str());

            throw std::runtime_error(
                "PowerShell failed while contacting Groq.");
        }

        std::ifstream response(
            responseFile,
            std::ios::binary);

        if (!response)
        {
            std::remove(requestFile.c_str());
            std::remove(responseFile.c_str());
            std::remove(scriptFile.c_str());

            throw std::runtime_error(
                "Unable to read Groq response.");
        }

        std::ostringstream buffer;
        buffer << response.rdbuf();

        const std::string responseBody =
            buffer.str();

        std::remove(requestFile.c_str());
        std::remove(responseFile.c_str());
        std::remove(scriptFile.c_str());

        return responseBody;
    }

    std::string build_prompt(
        std::size_t files_scanned,
        std::uintmax_t total_bytes,
        const std::vector<DuplicateGroup> &groups)
    {
        std::uintmax_t wastedBytes = 0;
        std::size_t duplicateFiles = 0;

        for (const auto &group : groups)
        {
            if (group.files.size() >= 2)
            {
                duplicateFiles += group.files.size() - 1;

                wastedBytes +=
                    group.file_size *
                    (group.files.size() - 1);
            }
        }

        std::ostringstream prompt;

        prompt
            << "You are the AI analysis layer for DupCleaner, "
               "a C++17 command-line utility for finding duplicate files.\n\n"

            << "Your task is to analyze the scan metadata provided below "
               "and produce a concise, useful explanation for the user.\n\n"

            << "============================================================\n"
            << "DUPCLEANER CAPABILITIES\n"
            << "============================================================\n"

            << "DupCleaner currently does only the following:\n"
            << "- Recursively scans a directory by default.\n"
            << "- Can optionally scan only the top-level directory.\n"
            << "- Records file paths and file sizes.\n"
            << "- Groups candidate files by identical file size.\n"
            << "- Hashes same-size candidates using FNV-1a.\n"
            << "- Treats files with the same size and hash as duplicates.\n"
            << "- Generates a timestamped text report.\n"
            << "- Can delete duplicate copies only when the user explicitly "
               "runs the deletion option and confirms by typing DELETE.\n\n"

            << "DupCleaner DOES NOT currently provide:\n"
            << "- File type filters.\n"
            << "- File extension filters.\n"
            << "- File size thresholds.\n"
            << "- Hidden-file configuration.\n"
            << "- System-file configuration.\n"
            << "- Automatic deletion.\n"
            << "- AI-controlled deletion.\n"
            << "- Automatic file selection based on AI judgment.\n\n"

            << "NEVER recommend changing, enabling, or configuring a feature "
               "that DupCleaner does not currently support.\n"
            << "For example, do not suggest changing file-type filters, "
               "file-size thresholds, hidden-file settings, or system-file "
               "settings because these controls do not exist in DupCleaner.\n\n"

            << "============================================================\n"
            << "AI SAFETY AND FACTUALITY RULES\n"
            << "============================================================\n"

            << "1. You have NOT seen or inspected the contents of the files.\n"
            << "2. You only know the metadata provided below.\n"
            << "3. Never claim that you inspected, opened, or analyzed file contents.\n"
            << "4. Never invent information about what a file contains.\n"
            << "5. Never delete, modify, move, rename, or execute any file.\n"
            << "6. Never instruct the program to perform deletion automatically.\n"
            << "7. Recommendations must be grounded only in the supplied metadata "
               "and the actual capabilities of DupCleaner.\n"
            << "8. You may tell the user which duplicate groups are worth "
               "reviewing based on wasted storage, duplicate count, and path "
               "patterns visible in the metadata.\n"
            << "9. If there are no duplicate groups, explicitly say that no "
               "duplicate cleanup is currently identified.\n"
            << "10. Do not invent additional CLI flags or functionality.\n"
            << "11. Use ASCII characters only. Do not use emojis, smart quotes, "
               "em dashes, en dashes, special mathematical symbols, or other "
               "Unicode characters. Use normal ASCII punctuation such as "
               "\"-\", \":\", and \".\".\n\n"

            << "============================================================\n"
            << "SCAN STATISTICS\n"
            << "============================================================\n"

            << "Files scanned: "
            << files_scanned
            << "\n"

            << "Total bytes scanned: "
            << total_bytes
            << "\n"

            << "Duplicate groups: "
            << groups.size()
            << "\n"

            << "Duplicate files: "
            << duplicateFiles
            << "\n"

            << "Recoverable bytes: "
            << wastedBytes
            << "\n\n"

            << "============================================================\n"
            << "DUPLICATE GROUP DATA\n"
            << "============================================================\n"

            << "The duplicate groups are already sorted by wasted storage, "
               "largest first.\n"
            << "Only the first 25 groups are supplied to the AI. "
               "The aggregate statistics above cover the full scan.\n\n";

        constexpr std::size_t MAX_GROUPS = 25;

        const std::size_t groupCount =
            std::min(groups.size(), MAX_GROUPS);

        for (std::size_t i = 0; i < groupCount; ++i)
        {
            const auto &group = groups[i];

            const std::uintmax_t wasted =
                group.file_size *
                (group.files.size() - 1);

            prompt
                << "Group "
                << (i + 1)
                << "\n"

                << "File size: "
                << group.file_size
                << " bytes\n"

                << "Copies: "
                << group.files.size()
                << "\n"

                << "Wasted storage: "
                << wasted
                << " bytes\n"

                << "Paths:\n";

            for (const auto &file : group.files)
            {
                prompt
                    << "- "
                    << file.path.string()
                    << "\n";
            }

            prompt << "\n";
        }

        prompt
            << "============================================================\n"
            << "RESPONSE FORMAT\n"
            << "============================================================\n\n"

            << "Produce exactly these sections:\n\n"

            << "AI SCAN SUMMARY\n"
            << "Write 2-4 concise sentences explaining what the scan found. "
               "Mention total duplicates and recoverable storage when relevant. "
               "When duplicates exist, mention the largest sources of wasted "
               "storage based on the supplied groups.\n\n"

            << "CLEANUP RECOMMENDATIONS\n";

        if (groups.empty())
        {
            prompt
                << "Because there are no duplicate groups, say that no "
                   "duplicate cleanup is currently identified. Give at most "
                   "2 practical next-step recommendations that are actually "
                   "possible with the current DupCleaner functionality, such "
                   "as scanning another directory.\n\n";
        }
        else
        {
            prompt
                << "Give 3-5 concise recommendations based only on the supplied "
                   "duplicate groups and path metadata. Prioritize groups with "
                   "high wasted storage and useful path patterns. Phrase them "
                   "as things the user should review or consider, not actions "
                   "the AI will perform. Do not select files for automatic "
                   "deletion.\n\n";
        }

        prompt
            << "Finish with exactly one sentence stating that deletion still "
               "requires explicit user confirmation in DupCleaner.\n";

        return prompt.str();
    }
}

std::string AIAnalyzer::human_size(std::uintmax_t bytes)
{
    const char *units[] =
        {
            "B",
            "KB",
            "MB",
            "GB",
            "TB"};

    double size =
        static_cast<double>(bytes);

    int unitIndex = 0;

    while (size >= 1024.0 && unitIndex < 4)
    {
        size /= 1024.0;
        ++unitIndex;
    }

    std::ostringstream out;

    out << std::fixed
        << std::setprecision(2)
        << size
        << " "
        << units[unitIndex];

    return out.str();
}

std::string AIAnalyzer::analyze(
    std::size_t files_scanned,
    std::uintmax_t total_bytes,
    const std::vector<DuplicateGroup> &groups)
{
    const char *key =
        std::getenv("GROQ_API_KEY");

    if (key == nullptr ||
        std::string(key).empty())
    {
        throw std::runtime_error(
            "GROQ_API_KEY environment variable is not set.");
    }

    const std::string prompt =
        build_prompt(
            files_scanned,
            total_bytes,
            groups);

    std::ostringstream body;

    body
        << "{"
        << "\"model\":\""
        << GROQ_MODEL
        << "\","

        << "\"messages\":["

        << "{"
        << "\"role\":\"system\","
        << "\"content\":\""
        << json_escape(
               "You are DupCleaner's storage-analysis assistant. "
               "Use only the metadata provided by the program. "
               "Do not invent capabilities, facts, file contents, "
               "or actions. Never perform or authorize file deletion. "
               "Return ASCII-only text.")
        << "\""
        << "},"

        << "{"
        << "\"role\":\"user\","
        << "\"content\":\""
        << json_escape(prompt)
        << "\""
        << "}"

        << "],"

        << "\"temperature\":0.2,"
        << "\"max_completion_tokens\":700"

        << "}";

    const std::string response =
        run_powershell_request(
            key,
            body.str());

    return extract_json_string(
        response,
        "content");
}