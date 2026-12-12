#include "assert.hpp"
#include "core/result.hpp"

FC_TEST(resultOkHoldsValue)
{
    FC_CHECK(fc::Ok(5).value() == 5);
}
