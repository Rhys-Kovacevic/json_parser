// Robust C++14 CLI to extract only "name", "description", "hash", and "index" from a variety of JSON layouts.
// Handles:
//  - single top-level item object (your sample),
//  - top-level array of items,
//  - top-level object whose properties map hash->item,
//  - newline-delimited JSON (NDJSON) as a fallback.
// Requires nlohmann::json single-header (https://github.com/nlohmann/json).
// Usage: json_filter <input.json> [output.json]
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include "json.hpp"

using json = nlohmann::json;

static void printUsage(const char* prog)
{
    std::cerr << "Usage: " << prog << " <input.json> [output.json]\n";
}

static json filterItem(const json& item, const std::string& origKey = "")
{
    json out = json::object();

    // name: prefer displayProperties.name
    if (item.contains("displayProperties") && item["displayProperties"].is_object() && item["displayProperties"].contains("name"))
    {
        out["name"] = item["displayProperties"]["name"];
    }
    else if (item.contains("name"))
    {
        out["name"] = item["name"];
    }

    // description: prefer displayProperties.description
    if (item.contains("displayProperties") && item["displayProperties"].is_object() && item["displayProperties"].contains("description"))
    {
        out["description"] = item["displayProperties"]["description"];
    }
    else if (item.contains("description"))
    {
        out["description"] = item["description"];
    }

    if (item.contains("hash"))
    {
        out["hash"] = item["hash"];
    }
    else if (!origKey.empty())
    {
        // If origKey is numeric, try to convert to integer type, otherwise keep as string
        try
        {
            size_t pos = 0;
            long long v = std::stoll(origKey, &pos);
            if (pos == origKey.size()) out["hash"] = v;
            else out["hash"] = origKey;
        }
        catch (...)
        {
            out["hash"] = origKey;
        }
    }

    if (item.contains("index"))
    {
        out["index"] = item["index"];
    }

    return out;
}

static bool tryParseAll(const std::string& content, json& j, std::string& err)
{
    try
    {
        j = json::parse(content);
        return true;
    }
    catch (const std::exception& ex)
    {
        err = ex.what();
        return false;
    }
}

// Returns true if `s` is empty or only whitespace
static bool is_blank_string(const std::string& s)
{
    auto it = std::find_if_not(s.begin(), s.end(), [](unsigned char c) { return std::isspace(c); });
    return it == s.end();
}

// Returns true when the filtered item has a non-empty name
static bool has_nonempty_name(const json& filtered)
{
    if (!filtered.contains("name")) return false;
    if (!filtered["name"].is_string()) return false;
    return !is_blank_string(filtered["name"].get<std::string>());
}

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 3)
    {
        printUsage(argv[0]);
        return 1;
    }

    const std::string inputPath = argv[1];
    const std::string outputPath = (argc == 3) ? argv[2] : "";

    std::ifstream in(inputPath, std::ios::in | std::ios::binary);
    if (!in)
    {
        std::cerr << "Failed to open input file: " << inputPath << '\n';
        return 2;
    }

    // Read whole file into string (safe for most large-but-not-huge files).
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string content = ss.str();

    json j;
    std::string parseErr;
    bool parsed = tryParseAll(content, j, parseErr);

    // Keep named items first and unnamed (empty name) last, preserving relative order.
    std::vector<json> namedResults;
    std::vector<json> unnamedResults;

    auto push_filtered = [&](const json& item, const std::string& origKey = "")
        {
            json out = filterItem(item, origKey);
            if (has_nonempty_name(out)) namedResults.push_back(out);
            else unnamedResults.push_back(out);
        };

    if (!parsed)
    {
        // Try NDJSON: parse line by line
        std::istringstream lines(content);
        std::string line;
        bool any = false;
        while (std::getline(lines, line))
        {
            if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue;
            try
            {
                json entry = json::parse(line);
                if (entry.is_object())
                {
                    push_filtered(entry);
                    any = true;
                }
            }
            catch (...)
            {
                // ignore bad lines
            }
        }

        if (!any)
        {
            std::cerr << "Failed to parse JSON (raw): " << parseErr << "\n";
            std::cerr << "Also attempted NDJSON fallback; no valid items found.\n";
            return 3;
        }
    }
    else
    {
        if (j.is_array())
        {
            for (const auto& item : j)
            {
                if (item.is_object())
                {
                    push_filtered(item);
                }
            }
        }
        else if (j.is_object())
        {
            // Determine if it's a single item (has displayProperties/name/hash/index) or a mapping
            bool looksLikeItem = j.contains("displayProperties") || j.contains("name") || j.contains("hash") || j.contains("index");
            if (looksLikeItem)
            {
                // treat as single item
                push_filtered(j);
            }
            else
            {
                // treat as mapping: key -> item
                for (auto it = j.begin(); it != j.end(); ++it)
                {
                    const std::string key = it.key();
                    const json& val = it.value();
                    if (val.is_object())
                    {
                        push_filtered(val, key);
                    }
                }
            }
        }
        else
        {
            std::cerr << "Parsed JSON is neither object nor array.\n";
            return 4;
        }
    }

    // Merge named then unnamed so empty-name entries appear at the bottom.
    std::vector<json> results;
    results.reserve(namedResults.size() + unnamedResults.size());
    for (auto& r : namedResults) results.push_back(r);
    for (auto& r : unnamedResults) results.push_back(r);

    // Output: if single result, emit object; otherwise emit array
    json output;
    if (results.size() == 1)
    {
        output = results.front();
    }
    else
    {
        output = json::array();
        for (const auto& r : results) output.push_back(r);
    }

    // Write result
    if (!outputPath.empty())
    {
        std::ofstream outFile(outputPath, std::ios::out | std::ios::binary);
        if (!outFile)
        {
            std::cerr << "Failed to open output file: " << outputPath << '\n';
            return 5;
        }
        outFile << output.dump(2) << '\n';
    }
    else
    {
        std::cout << output.dump(2) << '\n';
    }

    return 0;
}