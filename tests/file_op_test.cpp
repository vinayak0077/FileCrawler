#include "assert.hpp"

#include "core/file_op.hpp"
#include "core/op_job.hpp"

FC_TEST(FileOpCanBeConstructed) {
    fc::FileOp op;
    op.kind = fc::FileOpKind::Delete;
    op.sources = {L"C:\\temp\\a.txt"};

    FC_CHECK(op.sources.size() == 1);
    FC_CHECK(op.toRecycleBin);
    FC_CHECK(op.destination.empty());
}

FC_TEST(OpJobStartsIdle) {
    fc::OpJob job;

    FC_CHECK(!job.cancel.load());
    FC_CHECK(job.percent.load() == 0);
    FC_CHECK(job.result.ok());
}
