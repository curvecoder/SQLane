#include "OpenEditor/EditContextBase.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using OpenEditor::EditContextBase;

namespace {

// Records the notifications in the order the storage would send them.
class RecordingContext final : public EditContextBase {
public:
    void OnChangedLines(int startLine, int endLine) override { Record("lines", startLine, endLine); }
    void OnChangedLinesQuantity(int line, int quantity) override { Record("quantity", line, quantity); }
    void OnChangedLinesStatus(int startLine, int endLine) override { Record("status", startLine, endLine); }
    void OnSettingsChanged() override { m_calls.emplace_back("settings"); }

    [[nodiscard]] const std::vector<std::string>& Calls() const { return m_calls; }

private:
    void Record(const char* what, int first, int second)
    {
        m_calls.push_back(std::string(what) + ":" + std::to_string(first) + ":" + std::to_string(second));
    }

    std::vector<std::string> m_calls;
};

void NotifyEverything(EditContextBase& context)
{
    context.OnChangedLines(2, 5);
    context.OnChangedLinesQuantity(7, -3);
    context.OnChangedLinesStatus(1, 1);
    context.OnSettingsChanged();
}

} // namespace

TEST_CASE("Notifications_WhenSentThroughTheInterface_ReachTheContextWithTheirArguments")
{
    RecordingContext context;

    NotifyEverything(context);

    CHECK(context.Calls() ==
          std::vector<std::string>{"lines:2:5", "quantity:7:-3", "status:1:1", "settings"});
}
