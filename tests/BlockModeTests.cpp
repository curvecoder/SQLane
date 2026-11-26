#include "OpenEditor/BlockMode.h"

using OpenEditor::EBlockMode;

namespace {

constexpr int Stored(EBlockMode mode)
{
    return static_cast<int>(mode);
}

} // namespace

// The workspace file (`block_mode`) and the recent file list (`sel_md`) store the mode as an integer.
static_assert(Stored(EBlockMode::Stream) == 0);
static_assert(Stored(EBlockMode::Column) == 1);
static_assert(Stored(EBlockMode::Undefined) == 2);
