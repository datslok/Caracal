#include "base/settings.h"

#include <charconv>
#include <format>
#include <optional>
#include <string_view>

namespace base {

namespace {

// "a, b or c": the words of a choice, as a person would list them.
std::string listedNames(const char* const* names, int count) {
    std::string text;
    for (int index = 0; index < count; ++index) {
        if (index > 0) {
            text += index + 1 == count ? " or " : ", ";
        }
        text += names[index];
    }
    return text;
}

// The whole text as a whole number, or nothing: no spaces, signs only in front, no trailing characters. from_chars
// refuses empty text itself.
std::optional<std::int64_t> wholeNumber(std::string_view text) {
    std::int64_t number = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return number;
}

// Keeps the dotted name of the group being walked, so each visitor sees a field's full name.
class NamingVisitor : public SettingsVisitor {
protected:
    std::string fullName(const char* name) const {
        return prefix + name;
    }

    void visitGroup(const char* name, const std::function<void()>& contents) override {
        std::string outer = prefix;
        prefix += std::string(name) + ".";
        contents();
        prefix = outer;
    }

private:
    std::string prefix;
};

// Sets the one field named by an assignment, if any, and says why its value was refused.
class Setter : public NamingVisitor {
public:
    explicit Setter(const SettingAssignment& assignment) : assignment(assignment) {}

    bool found = false;
    std::optional<std::string> problem;

protected:
    void visitBool(const char* name, const char*, bool& value) override {
        if (!isNamed(name)) {
            return;
        }
        if (assignment.value == "true" || assignment.value == "false") {
            value = assignment.value == "true";
        } else {
            refuse("true or false");
        }
    }

    void visitInteger(const char* name, const char*, std::int64_t& value, const IntegerLimits& limits) override {
        if (!isNamed(name)) {
            return;
        }
        std::optional<std::int64_t> number = wholeNumber(assignment.value);
        if (number && *number >= limits.min && *number <= limits.max) {
            value = *number;
        } else {
            refuse(std::format("a whole number from {} to {}", limits.min, limits.max));
        }
    }

    void visitText(const char* name, const char*, std::string& value, const TextLimits& limits) override {
        if (!isNamed(name)) {
            return;
        }
        if (assignment.value.size() <= limits.maxBytes) {
            value = assignment.value;
        } else {
            refuse(std::format("text of at most {} bytes", limits.maxBytes));
        }
    }

    void visitChoice(const char* name, const char*, int& index, const char* const* names, int count) override {
        if (!isNamed(name)) {
            return;
        }
        for (int candidate = 0; candidate < count; ++candidate) {
            if (assignment.value == names[candidate]) {
                index = candidate;
                return;
            }
        }
        refuse(listedNames(names, count));
    }

private:
    bool isNamed(const char* name) {
        if (fullName(name) != assignment.name) {
            return false;
        }
        found = true;
        return true;
    }

    void refuse(const std::string& takes) {
        problem = std::format("'{}' takes {}, not '{}'", assignment.name, takes, assignment.value);
    }

    const SettingAssignment& assignment;
};

// Writes a line per field: its name, value, what it takes and what it does.
class Lister : public NamingVisitor {
public:
    std::vector<std::string> lines;

protected:
    void visitBool(const char* name, const char* about, bool& value) override {
        add(name, value ? "true" : "false", "true or false", about);
    }

    void visitInteger(const char* name, const char* about, std::int64_t& value, const IntegerLimits& limits) override {
        add(name, std::to_string(value), std::format("{} to {}", limits.min, limits.max), about);
    }

    void visitText(const char* name, const char* about, std::string& value, const TextLimits& limits) override {
        add(name, value, std::format("text, at most {} bytes", limits.maxBytes), about);
    }

    void visitChoice(const char* name, const char* about, int& index, const char* const* names, int count) override {
        add(name, names[index], listedNames(names, count), about);
    }

private:
    void add(const char* name, const std::string& value, const std::string& takes, const char* about) {
        lines.push_back(std::format("{} = {}  ({})  {}", fullName(name), value, takes, about));
    }
};

} // namespace

// One walk of the whole tree per assignment: a run sets a handful, and the tree is small, so this stays simple.
std::vector<std::string> applySettings(const SettingsWalk& walk, const std::vector<SettingAssignment>& assignments) {
    std::vector<std::string> problems;
    for (const SettingAssignment& assignment : assignments) {
        Setter setter(assignment);
        walk(setter);
        if (!setter.found) {
            problems.push_back(std::format("unknown setting '{}': caracal settings lists them", assignment.name));
        } else if (setter.problem) {
            problems.push_back(*setter.problem);
        }
    }
    return problems;
}

std::vector<std::string> listSettings(const SettingsWalk& walk) {
    Lister lister;
    walk(lister);
    return lister.lines;
}

} // namespace base
