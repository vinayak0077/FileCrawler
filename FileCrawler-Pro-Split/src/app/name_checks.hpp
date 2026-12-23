#pragma once

#include "core/file_op.hpp"
#include "core/item_name.hpp"
#include "core/result.hpp"

#include <set>

namespace fc::app {

inline Path childPath(const Path& parent, const std::wstring& leaf)
{
    return parent + (parent.ends_with(L'\\') || parent.ends_with(L'/') ? L"" : L"\\") + leaf;
}

inline Path renamedPath(const Path& source, const std::wstring& leaf)
{
    return source.substr(0, source.find_last_of(L"\\/") + 1) + leaf;
}

// Run twice for a batch. The preview may skip occupied targets. After confirmation
// reject any new collision before sending the first operation to the shell.
template<class Less, class Exists, class Cancel>
Result<void> checkNames(FileOp& op, bool preview, size_t& skipped, Less less, Exists exists, Cancel cancelled)
{
    const bool rename = op.kind == FileOpKind::Rename;
    if (!rename && op.kind != FileOpKind::NewFile && op.kind != FileOpKind::NewFolder) return Ok();
    const bool batch = !op.newNames.empty();
    if (preview && (!rename || !batch)) return Fail(ErrorCode::InvalidArgument, L"Select a batch first.");
    if (rename && (op.sources.empty() || (batch && op.newNames.size() != op.sources.size())))
        return Fail(ErrorCode::InvalidArgument, L"Select the items again.");
    std::set<Path, Less> targets(less);
    size_t kept = 0;
    const size_t count = rename ? op.sources.size() : 1;
    for (size_t i = 0; i < count; ++i) {
        if (cancelled()) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        const auto& name = batch ? op.newNames[i] : op.newName;
        if (const auto* why = names::problem(name)) return Fail(ErrorCode::InvalidArgument, why);
        const auto target = rename ? renamedPath(op.sources[i], name) : childPath(op.destination, name);
        const bool same = rename && !less(target, op.sources[i]) && !less(op.sources[i], target);
        bool taken = (rename && target == op.sources[i]) || (batch && !targets.insert(target).second);
        if (!taken && !same) {
            auto present = exists(target);
            if (!present.ok()) return present.error();
            taken = present.value();
        }
        if (taken) {
            if (!preview) return Fail(ErrorCode::InvalidArgument,
                L"An item named \"" + name + L"\" already exists. Choose another name.", 183);
            ++skipped;
            continue;
        }
        if (preview && kept != i) {
            op.sources[kept] = std::move(op.sources[i]);
            op.newNames[kept] = std::move(op.newNames[i]);
        }
        ++kept;
    }
    if (preview) {
        op.sources.resize(kept);
        op.newNames.resize(kept);
        if (!kept) return Fail(ErrorCode::InvalidArgument,
            L"Nothing to rename. All names are unchanged, duplicated or already taken. Try another base name.");
    }
    return Ok();
}

} // namespace fc::app
