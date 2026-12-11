/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include "HealthCheck/HealthReportWriter.h"

#include "HealthCheck/Finding.h"
#include "HealthCheck/NameMasker.h"
#include "HealthCheck/Thresholds.h"
#include "Text/JsonWriter.h"
#include "Text/MarkdownTableWriter.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <ostream>
#include <string>
#include <vector>

namespace HealthCheck {

namespace {

constexpr std::array<Section, 5> ReportSections{Section::Storage, Section::Security, Section::Sessions,
                                                Section::Objects, Section::Instance};
constexpr std::array<Severity, 3> Severities{Severity::Critical, Severity::Warning, Severity::Information};
// The summary names the most severe findings only: the sections hold them all.
constexpr std::size_t SummaryFindings = 5;

const char* SeverityLabel(Severity severity)
{
    switch (severity) {
    case Severity::Critical:
        return "Critical";
    case Severity::Warning:
        return "Warning";
    case Severity::Information:
        break;
    }
    return "Information";
}

const char* SectionTitle(Section section)
{
    switch (section) {
    case Section::Storage:
        return "Storage and space";
    case Section::Security:
        return "Users and security";
    case Section::Sessions:
        return "Sessions and activity (snapshot)";
    case Section::Objects:
        return "Objects and maintenance";
    case Section::Instance:
        break;
    }
    return "Instance health";
}

std::string ObjectText(const ObjectRef& object, NameMasker& masker)
{
    const std::string owner = masker.MaskUser(object.owner);
    std::string qualified = object.name;
    if (!owner.empty()) {
        qualified = object.name.empty() ? owner : owner + "." + object.name;
    }
    if (object.kind.empty() || qualified.empty()) {
        return object.kind + qualified;
    }
    return object.kind + " " + qualified;
}

std::string ScriptText(const Finding& finding, NameMasker& masker)
{
    static const std::string Placeholder = "{owner}";
    const std::string owner = masker.MaskUser(finding.object.owner);
    std::string script = finding.script;
    for (std::size_t at = script.find(Placeholder); at != std::string::npos;
         at = script.find(Placeholder, at + owner.size())) {
        script.replace(at, Placeholder.size(), owner);
    }
    return script;
}

// The findings of the results that pass the filter, most severe first; equal severities keep the order of the
// checks.
template <typename Filter>
std::vector<const Finding*> FindingsBySeverity(const std::vector<CheckResult>& results, Filter filter)
{
    std::vector<const Finding*> findings;
    for (const CheckResult& result : results) {
        if (!filter(result)) {
            continue;
        }
        std::transform(result.findings.begin(), result.findings.end(), std::back_inserter(findings),
                       [](const Finding& finding) { return &finding; });
    }
    std::stable_sort(findings.begin(), findings.end(), [](const Finding* left, const Finding* right) {
        return left->severity < right->severity;
    });
    return findings;
}

std::string JoinTitles(const std::vector<const CheckResult*>& results)
{
    std::string titles;
    for (const CheckResult* result : results) {
        if (!titles.empty()) {
            titles += ", ";
        }
        titles += result->title;
    }
    return titles;
}

void WriteHeader(std::ostream& out, const ReportContext& context, NameMasker& masker)
{
    out << "# Health report: " << masker.MaskDatabase(context.database) << " (" << context.version;
    if (!context.container.empty()) {
        out << ", container " << masker.MaskDatabase(context.container);
    }
    out << ")\n\nGenerated on " << context.generatedAt << " by " << context.product << ", account "
        << masker.MaskUser(context.account) << ", " << (context.mode == CheckMode::Quick ? "quick" : "full")
        << " mode.\n\n";
    if (context.scope.empty()) {
        return;
    }
    // The patterns would show the names the masking hides.
    if (masker.IsEnabled()) {
        out << "Scope: limited by the user; the patterns are masked with the names.\n\n";
        return;
    }
    for (const std::string& line : context.scope) {
        out << "Scope: " << line << "\n";
    }
    out << "\n";
}

void WriteSummary(std::ostream& out, const std::vector<CheckResult>& results, NameMasker& masker)
{
    const std::vector<const Finding*> findings =
        FindingsBySeverity(results, [](const CheckResult& /*result*/) { return true; });

    out << "## Summary\n\n";
    Text::MarkdownTableWriter table(
        out, {{"Severity", Text::MarkdownAlignment::Left}, {"Findings", Text::MarkdownAlignment::Right}});
    table.WriteHeader();
    for (const Severity severity : Severities) {
        const auto count =
            std::count_if(findings.begin(), findings.end(),
                          [severity](const Finding* finding) { return finding->severity == severity; });
        table.WriteRow({SeverityLabel(severity), std::to_string(count)});
    }
    out << "\n";

    if (findings.empty()) {
        out << "No finding in the checks that ran.\n\n";
    } else {
        out << "Most severe findings:\n\n";
        const std::size_t listed = std::min(findings.size(), SummaryFindings);
        for (std::size_t index = 0; index < listed; ++index) {
            const Finding& finding = *findings.at(index);
            out << "- **" << SeverityLabel(finding.severity) << "**: " << finding.title << " ("
                << ObjectText(finding.object, masker) << ")\n";
        }
        out << "\n";
    }

    const auto notRun = std::count_if(results.begin(), results.end(), [](const CheckResult& result) {
        return result.status == CheckStatus::NotRun;
    });
    if (notRun == 1) {
        out << "1 check did not run: see \"Checks not run\".\n\n";
    } else if (notRun > 1) {
        out << notRun << " checks did not run: see \"Checks not run\".\n\n";
    }
}

void WriteSection(std::ostream& out, Section section, const std::vector<CheckResult>& results,
                  NameMasker& masker)
{
    std::vector<const CheckResult*> done;
    std::vector<const CheckResult*> notRun;
    for (const CheckResult& result : results) {
        if (result.section == section) {
            (result.status == CheckStatus::Done ? done : notRun).push_back(&result);
        }
    }

    out << "## " << SectionTitle(section) << "\n\n";
    if (done.empty()) {
        out << (notRun.empty() ? "No check in this version.\n\n"
                               : "No check ran in this section: see \"Checks not run\".\n\n");
        return;
    }
    out << "Checks: " << JoinTitles(done) << ".\n\n";
    if (!notRun.empty()) {
        out << "Not run: " << JoinTitles(notRun) << ", see \"Checks not run\".\n\n";
    }

    const std::vector<const Finding*> findings = FindingsBySeverity(
        results, [section](const CheckResult& result) { return result.section == section; });
    if (findings.empty()) {
        out << "No finding.\n\n";
        return;
    }
    Text::MarkdownTableWriter table(out, {{"Severity"}, {"Object"}, {"Finding"}, {"Detail"}});
    table.WriteHeader();
    for (const Finding* finding : findings) {
        table.WriteRow({SeverityLabel(finding->severity), ObjectText(finding->object, masker), finding->title,
                        finding->detail});
    }
    out << "\n";
}

void WriteChecksNotRun(std::ostream& out, const std::vector<CheckResult>& results)
{
    out << "## Checks not run\n\n";
    const bool allRan = std::none_of(results.begin(), results.end(), [](const CheckResult& result) {
        return result.status == CheckStatus::NotRun;
    });
    if (allRan) {
        out << "All checks ran.\n\n";
        return;
    }
    Text::MarkdownTableWriter table(out, {{"Check"}, {"Reason"}});
    table.WriteHeader();
    for (const CheckResult& result : results) {
        if (result.status == CheckStatus::NotRun) {
            table.WriteRow({result.title, result.notRunReason});
        }
    }
    out << "\n";
}

void WriteThresholds(std::ostream& out, const Thresholds& thresholds)
{
    out << "## Thresholds\n\n";
    Text::MarkdownTableWriter table(
        out, {{"Threshold", Text::MarkdownAlignment::Left}, {"Value", Text::MarkdownAlignment::Right}});
    table.WriteHeader();
    table.WriteRow({"Tablespace used, warning", std::to_string(thresholds.tablespaceWarningPercent) + " %"});
    table.WriteRow(
        {"Tablespace used, critical", std::to_string(thresholds.tablespaceCriticalPercent) + " %"});
    table.WriteRow(
        {"Password expiry, warning", std::to_string(thresholds.passwordExpiryWarningDays) + " days"});
    out << "\n";
}

void WriteScripts(std::ostream& out, const std::vector<CheckResult>& results, NameMasker& masker)
{
    out << "## Appendix: proposed scripts (not run)\n\n";
    bool first = true;
    for (const Section section : ReportSections) {
        const std::vector<const Finding*> findings = FindingsBySeverity(
            results, [section](const CheckResult& result) { return result.section == section; });
        for (const Finding* finding : findings) {
            if (finding->script.empty()) {
                continue;
            }
            if (!first) {
                out << "\n";
            }
            first = false;
            out << finding->title << " (" << ObjectText(finding->object, masker) << "):\n\n```sql\n"
                << ScriptText(*finding, masker) << "\n```\n";
        }
    }
    if (first) {
        out << "None.\n";
    }
}

void WriteMeasure(Text::JsonWriter& json, const Measure& measure, NameMasker& masker)
{
    json.BeginObject();
    json.Key("name");
    json.String(measure.name);
    json.Key("kind");
    json.String(measure.object.kind);
    json.Key("owner");
    json.String(masker.MaskUser(measure.object.owner));
    json.Key("object");
    json.String(measure.object.name);
    json.Key("value");
    if (Text::JsonWriter::IsJsonNumber(measure.value)) {
        json.RawNumber(measure.value);
    } else {
        json.String(measure.value);
    }
    json.Key("unit");
    json.String(measure.unit);
    json.EndObject();
}

} // namespace

void WriteHealthReport(std::ostream& out, const ReportContext& context,
                       const std::vector<CheckResult>& results, const Thresholds& thresholds,
                       NameMasker& masker)
{
    WriteHeader(out, context, masker);
    WriteSummary(out, results, masker);
    for (const Section section : ReportSections) {
        WriteSection(out, section, results, masker);
    }
    WriteChecksNotRun(out, results);
    WriteThresholds(out, thresholds);
    WriteScripts(out, results, masker);
}

void WriteHealthMeasures(std::ostream& out, const ReportContext& context,
                         const std::vector<CheckResult>& results, NameMasker& masker)
{
    constexpr int Indent = 2;
    Text::JsonWriter json(out, Indent);
    json.BeginObject();
    json.Key("format");
    json.String("sqlane-health-measures");
    json.Key("formatVersion");
    json.RawNumber("1");
    json.Key("database");
    json.String(masker.MaskDatabase(context.database));
    json.Key("container");
    json.String(masker.MaskDatabase(context.container));
    json.Key("version");
    json.String(context.version);
    json.Key("generatedAt");
    json.String(context.generatedAt);
    json.Key("mode");
    json.String(context.mode == CheckMode::Quick ? "quick" : "full");
    json.Key("checks");
    json.BeginArray();
    for (const CheckResult& result : results) {
        json.BeginObject();
        json.Key("id");
        json.String(result.id);
        json.Key("status");
        json.String(result.status == CheckStatus::Done ? "done" : "not-run");
        if (result.status == CheckStatus::NotRun) {
            json.Key("reason");
            json.String(result.notRunReason);
        }
        json.Key("measures");
        json.BeginArray();
        for (const Measure& measure : result.measures) {
            WriteMeasure(json, measure, masker);
        }
        json.EndArray();
        json.EndObject();
    }
    json.EndArray();
    json.EndObject();
    json.Flush();
}

} // namespace HealthCheck
