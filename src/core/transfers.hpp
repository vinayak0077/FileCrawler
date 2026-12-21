#pragma once
#include "core/file_op.hpp"
#include <deque>
#include <cstdint>
#include <vector>
#include <string>
#include <utility>

namespace fc {

enum class Decision { Cancel, Skip, Both, Replace, Merge, Selected };
enum class Collision { Files, Folders, Mixed };
struct Choice {
    Decision action = Decision::Cancel;
    bool remaining = false;
};

// Metadata uses UTC Windows ticks. A zero date is unavailable.
struct ConflictFile {
    Path name;
    uint64_t incomingBytes{}, existingBytes{}, incomingTime{}, existingTime{};
    bool replace = false;
};
using ConflictFiles = std::vector<ConflictFile>;

inline Decision fileDecision(Decision action, const ConflictFile& row)
{
    if (action == Decision::Selected) return row.replace ? Decision::Replace : Decision::Skip;
    return action == Decision::Replace || action == Decision::Skip || action == Decision::Both
        ? action : Decision::Cancel;
}

struct Pending {
    FileOp op;
    std::wstring label;
};

class Transfers {
public:
    static constexpr size_t capacity = 16;
    static constexpr size_t historyLimit = 8;
    static constexpr unsigned delay = 300;
    static constexpr unsigned interval = 100;

    bool push(Pending item)
    {
        if (waiting.size() >= capacity) return false;
        waiting.push_back(std::move(item));
        return true;
    }
    Pending pop()
    {
        auto item = std::move(waiting.front());
        waiting.pop_front();
        return item;
    }
    void record(std::wstring text)
    {
        if (history.size() == historyLimit) history.pop_back();
        history.push_front(std::move(text));
    }
    void cancel(size_t index)
    {
        if (index >= waiting.size()) return;
        record(L"Cancelled  " + waiting[index].label);
        waiting.erase(waiting.begin() + index);
    }
    std::deque<Pending> waiting;
    std::deque<std::wstring> history;
};

inline bool isTransfer(FileOpKind kind)
{
    return kind != FileOpKind::Rename && kind != FileOpKind::NewFile && kind != FileOpKind::NewFolder;
}

inline std::wstring transferLabel(const FileOp& op)
{
    const wchar_t* verb = L"Undo";
    switch (op.kind) {
    case FileOpKind::Copy: verb = L"Copy"; break;
    case FileOpKind::Move: verb = L"Move"; break;
    case FileOpKind::Zip: verb = L"Compress"; break;
    case FileOpKind::Extract: verb = L"Extract"; break;
    case FileOpKind::Eject: verb = L"Eject"; break;
    case FileOpKind::Restore: verb = L"Restore"; break;
    case FileOpKind::Delete: verb = op.toRecycleBin ? L"Recycle" : L"Delete"; break;
    case FileOpKind::Purge: verb = L"Delete permanently"; break;
    default: break;
    }
    std::wstring label = verb;
    if (!op.sources.empty()) {
        const auto& path = op.sources.front();
        label += L"  " + path.substr(path.find_last_of(L"\\/") + 1);
        if (op.sources.size() > 1) label += L" +" + std::to_wstring(op.sources.size() - 1);
    }
    return label;
}
} // namespace fc
