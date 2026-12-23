#pragma once
#include <iterator>
#include <string>
#include <string_view>

namespace fc::new_items {
struct Item {
    const wchar_t* group;
    const wchar_t* label;
    const wchar_t* suggestion;
    const char* starter = nullptr;
};

// Keep menu IDs separate from the shell, view and context menu commands.
inline constexpr int first = 5000;
inline constexpr Item items[] = {
    {L"", L"Folder\tCtrl+Shift+N", L"New folder"},
    {L"", L"Empty file", L"New file"},
    {L"", L"Text document\t.txt", L"New document.txt"},
    {L"", L"Markdown\t.md", L"Notes.md"},
    {L"Programming", L"C source\t.c", L"main.c"},
    {L"Programming", L"C++ source\t.cpp", L"main.cpp"},
    {L"Programming", L"C header\t.h", L"header.h"},
    {L"Programming", L"C++ header\t.hpp", L"header.hpp"},
    {L"Programming", L"Python\t.py", L"main.py"},
    {L"Programming", L"Java\t.java", L"Main.java"},
    {L"Programming", L"Rust\t.rs", L"main.rs"},
    {L"Web", L"HTML\t.html", L"index.html"},
    {L"Web", L"Stylesheet\t.css", L"style.css"},
    {L"Web", L"JavaScript\t.js", L"script.js"},
    {L"Web", L"TypeScript\t.ts", L"main.ts"},
    {L"Data", L"JSON\t.json", L"data.json"},
    {L"Data", L"CSV\t.csv", L"data.csv"},
    {L"Data", L"XML\t.xml", L"data.xml"},
    {L"Data", L"YAML\t.yaml", L"config.yaml"},
    {L"Data", L"SQL\t.sql", L"query.sql"},
    {L"Scripts", L"Batch\t.bat", L"script.bat"},
    {L"Scripts", L"PowerShell\t.ps1", L"script.ps1"},
    {L"Scripts", L"Shell\t.sh", L"script.sh"},
    {L"Starter templates", L"HTML page\t.html", L"index.html",
     "<!doctype html>\n<html lang=\"en\">\n<head>\n  <meta charset=\"utf-8\">\n"
     "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
     "  <title>Home</title>\n</head>\n<body>\n  <main></main>\n</body>\n</html>\n"},
    {L"Starter templates", L"C++ program\t.cpp", L"main.cpp",
     "#include <iostream>\n\nint main()\n{\n    std::cout << \"Hello, world!\\n\";\n    return 0;\n}\n"},
    {L"Starter templates", L"C++ header\t.hpp", L"header.hpp", "#pragma once\n\n"},
    {L"Starter templates", L"Python program\t.py", L"main.py",
     "def main():\n    print('Hello, world!')\n\n\nif __name__ == '__main__':\n    main()\n"},
    {L"Starter templates", L"JSON object\t.json", L"data.json", "{\n}\n"},
    {L"Starter templates", L"Project README\t.md", L"README.md",
     "# Project name\n\n## Overview\n\n## Getting started\n\n## Usage\n"},
    {L"", L"Custom file...", L"untitled.ext"},
};

inline constexpr const Item* lookup(int id)
{
    return id >= first && id < first + static_cast<int>(std::size(items)) ? &items[id - first] : nullptr;
}
inline std::wstring complete(const Item* item, std::wstring name)
{
    if (!item || name.empty() || name.find(L'.') != name.npos || item == &items[std::size(items)-1]) return name;
    const std::wstring_view suggested(item->suggestion);
    const auto dot = suggested.rfind(L'.');
    if (dot != suggested.npos) name += suggested.substr(dot);
    return name;
}
} // namespace fc::new_items
