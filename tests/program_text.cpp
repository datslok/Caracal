#include "program_text.h"

#include <format>
#include <stdexcept>

namespace {

using program::Op;

const char* opName(Op op) {
    switch (op) {
    case Op::integer:
        return "integer";
    case Op::makeList:
        return "makeList";
    case Op::copyList:
        return "copyList";
    case Op::listLength:
        return "listLength";
    case Op::sameNumbers:
        return "sameNumbers";
    case Op::lessNumbers:
        return "lessNumbers";
    case Op::lessEqualNumbers:
        return "lessEqualNumbers";
    case Op::checkLengthsMatch:
        return "checkLengthsMatch";
    case Op::checkRowsMatch:
        return "checkRowsMatch";
    case Op::listElement:
        return "listElement";
    case Op::listWindow:
        return "listWindow";
    case Op::writeWindow:
        return "writeWindow";
    case Op::fillWindow:
        return "fillWindow";
    case Op::setListElement:
        return "setListElement";
    case Op::lookAtElement:
        return "lookAtElement";
    case Op::lookAtPart:
        return "lookAtPart";
    case Op::lookAtResult:
        return "lookAtResult";
    case Op::tellInput:
        return "tellInput";
    case Op::tellHolder:
        return "tellHolder";
    case Op::tellAsCall:
        return "tellAsCall";
    case Op::lookAtHolder:
        return "lookAtHolder";
    case Op::liesInInput:
        return "liesInInput";
    case Op::tradePlaces:
        return "tradePlaces";
    case Op::tradeWindows:
        return "tradeWindows";
    case Op::checkWindowsApart:
        return "checkWindowsApart";
    case Op::checkNameKept:
        return "checkNameKept";
    case Op::appendToList:
        return "appendToList";
    case Op::removeFromList:
        return "removeFromList";
    case Op::liftFromList:
        return "liftFromList";
    case Op::moveElementDown:
        return "moveElementDown";
    case Op::cutList:
        return "cutList";
    case Op::reserveList:
        return "reserveList";
    case Op::clearList:
        return "clearList";
    case Op::shrinkList:
        return "shrinkList";
    case Op::decimal:
        return "decimal";
    case Op::readLocal:
        return "readLocal";
    case Op::takeLocal:
        return "takeLocal";
    case Op::takePlace:
        return "takePlace";
    case Op::giveLook:
        return "giveLook";
    case Op::handOver:
        return "handOver";
    case Op::writeLocal:
        return "writeLocal";
    case Op::readPlace:
        return "readPlace";
    case Op::writePlace:
        return "writePlace";
    case Op::addressOf:
        return "addressOf";
    case Op::add:
        return "add";
    case Op::subtract:
        return "subtract";
    case Op::multiply:
        return "multiply";
    case Op::divide:
        return "divide";
    case Op::floorDivide:
        return "floorDivide";
    case Op::remainder:
        return "remainder";
    case Op::power:
        return "power";
    case Op::negate:
        return "negate";
    case Op::convert:
        return "convert";
    case Op::equal:
        return "equal";
    case Op::notEqual:
        return "notEqual";
    case Op::less:
        return "less";
    case Op::lessEqual:
        return "lessEqual";
    case Op::greater:
        return "greater";
    case Op::greaterEqual:
        return "greaterEqual";
    case Op::logicalNot:
        return "logicalNot";
    case Op::andStart:
        return "andStart";
    case Op::orStart:
        return "orStart";
    case Op::shortCircuitEnd:
        return "shortCircuitEnd";
    case Op::choiceStart:
        return "choiceStart";
    case Op::choiceElse:
        return "choiceElse";
    case Op::choiceFirst:
        return "choiceFirst";
    case Op::choiceEnd:
        return "choiceEnd";
    case Op::call:
        return "call";
    case Op::print:
        return "print";
    case Op::isPicked:
        return "isPicked";
    case Op::checkHolds:
        return "checkHolds";
    case Op::checkApart:
        return "checkApart";
    case Op::printOption:
        return "printOption";
    case Op::maths:
        return "maths";
    case Op::windowFunction:
        return "windowFunction";
    case Op::ifStart:
        return "ifStart";
    case Op::elseStart:
        return "elseStart";
    case Op::ifEnd:
        return "ifEnd";
    case Op::loopStart:
        return "loopStart";
    case Op::exitUnless:
        return "exitUnless";
    case Op::loopEnd:
        return "loopEnd";
    case Op::makeInterval:
        return "makeInterval";
    case Op::intervalEnd:
        return "intervalEnd";
    case Op::inInterval:
        return "inInterval";
    case Op::makeRange:
        return "makeRange";
    case Op::inRange:
        return "inRange";
    case Op::makeTuple:
        return "makeTuple";
    case Op::tuplePart:
        return "tuplePart";
    case Op::forStart:
        return "forStart";
    case Op::breakLoop:
        return "breakLoop";
    case Op::continueLoop:
        return "continueLoop";
    case Op::returnValue:
        return "returnValue";
    }
    return "?";
}

// " u8", " boolean", or nothing for a type that gives no value.
// An unsigned type's value is held as its bits in an int64.
std::string integerText(std::int64_t value, program::Type type) {
    if (program::isUnsigned(type)) {
        return std::format(" {}", static_cast<std::uint64_t>(value));
    }
    return std::format(" {}", value);
}

std::string typeName(program::Type type, const program::TypeTable& types, const base::Interner& names) {
    switch (type) {
    case program::Type::nothing:
        return "";
    case program::Type::boolean:
        return " boolean";
    default:
        return " " + types.name(type, names);
    }
}

// A function's name, a copy's with its parameters' types: `double(f64)`.
std::string fullName(const program::Program& program, const base::Interner& names, const program::Function& function) {
    if (!function.symbol.empty()) {
        return std::string(function.symbol);
    }
    std::string name = function.structName ? std::string(names.text(*function.structName)) + "." : "";
    name += names.text(function.name);
    if (!function.namedByTypes) {
        return name;
    }
    name += "(";
    for (std::uint32_t parameter = 0; parameter < function.parameterCount; ++parameter) {
        const program::Type type = function.locals[program::LocalId{.value = parameter}].type;
        name += (parameter == 0 ? "" : ", ") + typeName(type, program.types, names).substr(1);
    }
    return name + ")";
}

const program::Function& named(const program::Program& program, const base::Interner& names,
                               std::string_view function) {
    if (function == "script") {
        return program.functions[program.script];
    }
    for (std::uint32_t id = 0; id < program.functions.size(); ++id) {
        const program::FunctionId functionId{.value = id};
        if (functionId != program.script && fullName(program, names, program.functions[functionId]) == function) {
            return program.functions[functionId];
        }
    }
    throw std::invalid_argument(std::format("no function named {}", function));
}

} // namespace

std::vector<std::string> programText(const program::Program& program, const base::Interner& names,
                                     std::string_view function) {
    const program::Function& checked = named(program, names, function);
    auto value = [&](std::uint32_t id) { return std::format("%{}", id); };
    auto local = [&](std::uint32_t id) { return std::format("L{}", id); };
    auto place = [&](std::uint32_t id, std::uint32_t path) {
        std::string text = local(id);
        for (std::uint32_t step = 0; step < program.paths[path]; ++step) {
            text += std::format("[{}]", program.paths[path + 1 + step]);
        }
        return text;
    };
    std::vector<std::string> lines;
    for (std::uint32_t index = 0; index < checked.instructions.size(); ++index) {
        const program::Instruction& instruction = checked.instructions[program::InstructionId{.value = index}];
        std::string line =
            std::format("{}: {}{}", index, opName(instruction.op), typeName(instruction.type, program.types, names));
        switch (instruction.op) {
        case Op::integer:
            line += integerText(program.integers[program::IntegerId{.value = instruction.first}], instruction.type);
            break;
        case Op::decimal:
            line += std::format(" {}", program.decimals[program::DecimalId{.value = instruction.first}]);
            break;
        case Op::readLocal:
        case Op::takeLocal:
            line += " " + local(instruction.first);
            break;
        case Op::writeLocal:
            line += std::format(" {} {}", local(instruction.first), value(instruction.second));
            break;
        case Op::isPicked:
            line += std::format(" {} {}", local(instruction.first), local(instruction.second));
            break;
        case Op::readPlace:
        case Op::takePlace:
        case Op::addressOf:
            line += " " + place(instruction.first, instruction.second);
            break;
        case Op::writePlace:
            line += std::format(" {} {}", place(instruction.first, instruction.third), value(instruction.second));
            break;
        case Op::lookAtPart:
            line += std::format(" {} {}", local(instruction.first), place(instruction.second, instruction.third));
            break;
        case Op::add:
        case Op::subtract:
        case Op::multiply:
        case Op::divide:
        case Op::floorDivide:
        case Op::remainder:
        case Op::power:
        case Op::equal:
        case Op::notEqual:
        case Op::less:
        case Op::lessEqual:
        case Op::greater:
        case Op::greaterEqual:
        case Op::inInterval:
        case Op::inRange:
        case Op::choiceEnd:
            line += std::format(" {} {}", value(instruction.first), value(instruction.second));
            break;
        case Op::tellInput:
            line += " " + local(instruction.first);
            break;
        case Op::tellHolder:
        case Op::tellAsCall:
            line += " " + value(instruction.first);
            break;
        case Op::lookAtHolder:
            line += std::format(" {} {}", local(instruction.first), value(instruction.second));
            break;
        case Op::liesInInput:
            line += std::format(" {} {}", value(instruction.first), instruction.second);
            break;
        case Op::makeRange:
            line += std::format(" {} by {}", value(instruction.first), value(instruction.second));
            break;
        case Op::call: {
            const program::Function& called = program.functions[program::FunctionId{.value = instruction.first}];
            line += " " + fullName(program, names, called);
            for (std::uint32_t argument = 0; argument < called.parameterCount; ++argument) {
                line += " " + value(program.arguments[instruction.second + argument].value);
            }
            break;
        }
        case Op::makeInterval:
            line += std::format(" {}{}{}{}{}", value(instruction.first), instruction.openStart ? "<" : "", "..",
                                instruction.openEnd ? "<" : "", value(instruction.second));
            break;
        case Op::forStart:
            line += std::format(" {} {}", local(instruction.first), value(instruction.second));
            break;
        case Op::makeTuple:
            for (std::size_t part = 0; part < program.types.shape(instruction.type).parts.size(); ++part) {
                line += " " + value(program.arguments[instruction.first + part].value);
            }
            break;
        case Op::tuplePart:
        case Op::intervalEnd:
            line += std::format(" {}[{}]", value(instruction.first), instruction.second);
            break;
        case Op::returnValue:
            if (instruction.type != program::Type::nothing) {
                line += " " + value(instruction.first);
            }
            break;
        case Op::choiceElse:
        case Op::choiceFirst:
        case Op::elseStart:
        case Op::ifEnd:
        case Op::loopStart:
        case Op::loopEnd:
        case Op::breakLoop:
        case Op::continueLoop:
            break;
        default:
            line += " " + value(instruction.first);
            break;
        }
        lines.push_back(std::move(line));
    }
    return lines;
}
