#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace base {

/*
 * One description of every setting, walked by many visitors (CLAUDE.md rule 5, ported from Ocelot). Each settings
 * struct has a visit() beside it that names its fields once: a camelCase name, what it does, the field, its limits.
 * Everything that needs the list of settings walks that one description: --set, caracal settings, later a project's
 * settings file. Nested structs are groups, so their fields' names join with dots: codegen.optimise.
 */

// The hard limits of a whole-number field; a value outside them is refused.
struct IntegerLimits {
    std::int64_t min = std::numeric_limits<std::int64_t>::min();
    std::int64_t max = std::numeric_limits<std::int64_t>::max();
};

// Text is capped, so a setting cannot be made to hold megabytes.
struct TextLimits {
    std::size_t maxBytes = 1024;
};

/*
 * A visitor sees each field in turn and may read or change it. The public functions are what visit() calls; the field
 * types that are not bool, int64 or text (other integers, enums) are converted here, once, so each visitor handles
 * only the basic kinds.
 */
class SettingsVisitor {
public:
    virtual ~SettingsVisitor() = default;

    void field(const char* name, const char* about, bool& value) {
        visitBool(name, about, value);
    }

    // Every integer type is seen as an int64, its limits narrowed to what the type holds, so a value the type cannot
    // hold is refused rather than cut.
    template <typename Integer>
        requires(std::is_integral_v<Integer> && !std::is_same_v<Integer, bool>)
    void field(const char* name, const char* about, Integer& value, const IntegerLimits& limits) {
        const IntegerLimits narrowed = {.min = std::max(limits.min, lowest<Integer>()),
                                        .max = std::min(limits.max, highest<Integer>())};
        std::int64_t seen = within(value, narrowed);
        visitInteger(name, about, seen, narrowed);
        value = static_cast<Integer>(std::clamp(seen, narrowed.min, narrowed.max));
    }

    void field(const char* name, const char* about, std::string& value, const TextLimits& limits) {
        visitText(name, about, value, limits);
    }

    // An enum whose values are 0, 1, 2... in the order of their names.
    template <typename Enum, std::size_t Count>
    void choice(const char* name, const char* about, Enum& value, const std::array<const char*, Count>& names) {
        int index = static_cast<int>(value);
        visitChoice(name, about, index, names.data(), static_cast<int>(Count));
        value = static_cast<Enum>(index);
    }

    // Fields that belong together (a struct inside a struct): their names start with the group's and a dot.
    void group(const char* name, const std::function<void()>& contents) {
        visitGroup(name, contents);
    }

protected:
    virtual void visitBool(const char* name, const char* about, bool& value) = 0;
    virtual void visitInteger(const char* name, const char* about, std::int64_t& value,
                              const IntegerLimits& limits) = 0;
    virtual void visitText(const char* name, const char* about, std::string& value, const TextLimits& limits) = 0;

    // index is 0..count-1 on the way in; a visitor that changes it keeps it in that range.
    virtual void visitChoice(const char* name, const char* about, int& index, const char* const* names, int count) = 0;

    virtual void visitGroup(const char* name, const std::function<void()>& contents) = 0;

private:
    // A value as an int64 within limits, compared by value: an unsigned value past int64's top is not wrapped first.
    template <typename Integer>
    static std::int64_t within(Integer value, const IntegerLimits& limits) {
        if (std::cmp_less(value, limits.min)) {
            return limits.min;
        }
        if (std::cmp_greater(value, limits.max)) {
            return limits.max;
        }
        return static_cast<std::int64_t>(value);
    }

    // The int64 range of an integer type: an unsigned type past int64's top is seen up to int64's top.
    template <typename Integer>
    static std::int64_t lowest() {
        return static_cast<std::int64_t>(std::numeric_limits<Integer>::min());
    }

    template <typename Integer>
    static std::int64_t highest() {
        if (std::cmp_greater(std::numeric_limits<Integer>::max(), std::numeric_limits<std::int64_t>::max())) {
            return std::numeric_limits<std::int64_t>::max();
        }
        return static_cast<std::int64_t>(std::numeric_limits<Integer>::max());
    }
};

// Walks one tree of settings: usually a lambda calling visit() on a struct.
using SettingsWalk = std::function<void(SettingsVisitor&)>;

// One --set: a setting's dotted name and its value as typed.
struct SettingAssignment {
    std::string name;
    std::string value;
};

// Sets each assignment's setting, in order, so the last of two for one setting wins. Returns a message for each that
// names no setting or holds a value the setting cannot take, in the order given; such a setting is left as it was.
std::vector<std::string> applySettings(const SettingsWalk& walk, const std::vector<SettingAssignment>& assignments);

// Every setting as a line, "codegen.optimise = 2  (0 to 3)  How hard to optimise", in the order visit() names them.
std::vector<std::string> listSettings(const SettingsWalk& walk);

} // namespace base
