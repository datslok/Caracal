#pragma once

#include "program/program.h"
#include "program/window_functions.h"

#include <cstdint>

namespace program {

/*
 * Calls `visit` with each earlier instruction whose value this one takes, by its number. Every Op is named, so the
 * compiler warns about a new one left out: what it takes could otherwise be freed or overwritten too early
 * (last_uses.h, lower/large_values.h).
 */
template <typename Visit>
void eachOperand(const Program& program, const Instruction& instruction, Visit visit) {
    const auto arguments = [&](std::uint32_t first, std::size_t count) {
        for (std::size_t argument = 0; argument < count; ++argument) {
            visit(program.arguments[first + argument].value);
        }
    };
    switch (instruction.op) {
    case Op::checkRowsMatch:
        arguments(instruction.first, instruction.second);
        return;
    case Op::integer:
    case Op::decimal:
    case Op::readLocal:
    case Op::takeLocal:
    case Op::takePlace:
    case Op::lookAtPart:
    case Op::isPicked:
    case Op::tellInput:
    case Op::readPlace:
    case Op::addressOf:
    case Op::choiceElse:
    case Op::choiceFirst:
    case Op::clearList:
    case Op::shrinkList:
    case Op::elseStart:
    case Op::ifEnd:
    case Op::loopStart:
    case Op::loopEnd:
    case Op::breakLoop:
    case Op::continueLoop:
        return;
    case Op::negate:
    case Op::convert:
    case Op::logicalNot:
    case Op::andStart:
    case Op::orStart:
    case Op::shortCircuitEnd:
    case Op::choiceStart:
    case Op::checkHolds:
    case Op::printOption:
    case Op::tuplePart:
    case Op::intervalEnd:
    case Op::copyList:
    case Op::giveLook:
    case Op::handOver:
    case Op::tellHolder:
    case Op::tellAsCall:
    case Op::liesInInput:
    case Op::listLength:
    case Op::ifStart:
    case Op::exitUnless:
        visit(instruction.first);
        return;
    case Op::lookAtResult:
    case Op::lookAtHolder:
    case Op::writeLocal:
    case Op::writePlace:
    case Op::appendToList:
    case Op::reserveList:
    case Op::liftFromList:
    case Op::cutList:
    case Op::forStart:
        visit(instruction.second);
        return;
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
    case Op::choiceEnd:
    case Op::makeInterval:
    case Op::inInterval:
    case Op::makeRange:
    case Op::inRange:
    case Op::sameNumbers:
    case Op::lessNumbers:
    case Op::lessEqualNumbers:
    case Op::checkLengthsMatch:
    case Op::listElement:
    case Op::listWindow:
    case Op::writeWindow:
    case Op::fillWindow:
    case Op::checkWindowsApart:
        visit(instruction.first);
        visit(instruction.second);
        return;
    case Op::tradePlaces:
    case Op::tradeWindows:
        for (const InstructionId place : program.trades[instruction.first].places) {
            visit(place.value);
        }
        return;
    case Op::checkApart:
        visit(instruction.first);
        visit(instruction.second);
        if (const std::optional<InstructionId>& position = program.apartChecks[instruction.third].position) {
            visit(position->value);
        }
        return;
    case Op::checkNameKept: {
        const NameCheck& check = program.nameChecks[instruction.first];
        if (!check.isNeeded) {
            return;
        }
        const auto visitElements = [&](const ElementsAt& at) {
            for (const InstructionId window : at.windows) {
                visit(window.value);
            }
            if (at.position) {
                visit(at.position->value);
            }
        };
        const auto visitPair = [&](const std::pair<ElementsAt, ElementsAt>& pair) {
            visitElements(pair.first);
            visitElements(pair.second);
        };
        for (const std::pair<ElementsAt, ElementsAt>& pair : check.positions) {
            visitPair(pair);
        }
        if (check.given) {
            for (const PlaceStep& step : check.given->steps) {
                if (step.elements) {
                    visitElements(*step.elements);
                }
            }
            if (check.given->elements) {
                visitPair(*check.given->elements);
            }
        }
        if (check.said.position) {
            visit(check.said.position->value);
        }
        return;
    }
    case Op::lookAtElement:
    case Op::removeFromList:
    case Op::moveElementDown:
        visit(instruction.second);
        visit(instruction.third);
        return;
    case Op::setListElement:
        visit(instruction.first);
        visit(instruction.second);
        visit(instruction.third);
        return;
    case Op::maths: {
        visit(instruction.first);
        const auto function = static_cast<MathsFunction>(instruction.second);
        if (function == MathsFunction::fastPower || function == MathsFunction::clamp) {
            visit(instruction.third);
        }
        return;
    }
    case Op::print:
        visit(instruction.first);
        if (instruction.second != 0) {
            const PrintStyle& style = program.printStyles[instruction.second - 1];
            for (const std::optional<InstructionId>& option : {style.decimals, style.width, style.all, style.aligned}) {
                if (option) {
                    visit(option->value);
                }
            }
        }
        return;
    case Op::returnValue:
        if (instruction.type != Type::nothing) {
            visit(instruction.first);
        }
        return;
    case Op::makeTuple:
        arguments(instruction.first, program.types.shape(instruction.type).parts.size());
        return;
    case Op::makeList:
        arguments(instruction.first, instruction.second);
        return;
    case Op::windowFunction:
        arguments(instruction.first, windowFunctions[instruction.second].parameters.size());
        return;
    case Op::call:
        arguments(instruction.second, program.functions[FunctionId{.value = instruction.first}].parameterCount);
        return;
    }
}

} // namespace program
