#pragma once

#include <cstdlib>
#include <stdexcept>
#include <string>

#ifndef MOSS_DEFAULT_ROOT
#define MOSS_DEFAULT_ROOT "/home/chenyunjie/moss-og"
#endif
#ifndef MOSS_DEFAULT_DATA_DIR
#define MOSS_DEFAULT_DATA_DIR ""
#endif

namespace MOSSRuntime {

inline std::string TrimTrailingSlashes(std::string path)
{
    while (path.size() > 1 && path.back() == '/')
        path.pop_back();
    return path;
}

inline std::string RootPath()
{
    const char *configured = std::getenv("MOSS_OG_ROOT");
    return TrimTrailingSlashes(configured && *configured ? configured : MOSS_DEFAULT_ROOT);
}

inline std::string Join(const std::string &base, const std::string &relative)
{
    if (base.empty())
        return relative;
    return base.back() == '/' ? base + relative : base + "/" + relative;
}

inline std::string DataPath()
{
    const char *configured = std::getenv("MOSS_DATA_DIR");
    std::string path = configured && *configured
        ? configured
        : (MOSS_DEFAULT_DATA_DIR[0] != '\0'
            ? MOSS_DEFAULT_DATA_DIR
            : Join(RootPath(), "data/ssb+"));
    path = TrimTrailingSlashes(path);
    return path + "/";
}

inline std::string SchemaPath()
{
    return Join(RootPath(), "engine/jql/Join_Path_Tree.json");
}

inline std::string QueryPath(const std::string &filename)
{
    if (filename.empty() || filename == "." || filename == ".." ||
        filename.find("..") != std::string::npos ||
        filename.find('/') != std::string::npos ||
        filename.find('\\') != std::string::npos ||
        filename.size() < 6 || filename.compare(filename.size() - 5, 5, ".json") != 0)
        throw std::invalid_argument("query argument must be a JSON filename such as Q11.json");

    for (unsigned char ch : filename)
    {
        const bool allowed = (ch >= 'a' && ch <= 'z') ||
                             (ch >= 'A' && ch <= 'Z') ||
                             (ch >= '0' && ch <= '9') ||
                             ch == '_' || ch == '-' || ch == '.';
        if (!allowed)
            throw std::invalid_argument("query filename contains an unsupported character");
    }
    return Join(Join(RootPath(), "jql"), filename);
}

} // namespace MOSSRuntime
