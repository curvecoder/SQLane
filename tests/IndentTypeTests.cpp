#include "OpenEditor/IndentType.h"

using OpenEditor::EIndent;

namespace {

constexpr int Stored(EIndent indent)
{
    return static_cast<int>(indent);
}

} // namespace

// The class settings store the type as an integer (IndentType, IndentType2), and the settings pages use it as
// a list index and a radio button offset.
static_assert(Stored(EIndent::None) == 0);
static_assert(Stored(EIndent::Auto) == 1);
static_assert(Stored(EIndent::Smart) == 2);
