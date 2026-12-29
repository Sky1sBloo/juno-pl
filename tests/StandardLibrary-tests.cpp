#include "doctest.h"
#include <algorithm>
#include <ostream>
#include <string>

import junopl.stl;
import junopl.metadata;

using JunoPL::FunctionInfo;
using JunoPL::JunoSTL;
using Qualifiers = FunctionInfo::Qualifiers;
using Operations = FunctionInfo::Operations;

TEST_CASE("STL - qualified lookup") {
    auto delay =
        JunoSTL::find(Qualifiers::GAME, "delay", Operations::INSTRUCTION);
    REQUIRE(delay.has_value());
    CHECK(delay->qualifier == Qualifiers::GAME);
    CHECK(delay->operation == Operations::INSTRUCTION);
    CHECK(delay->accepts(1));
    CHECK_FALSE(delay->accepts(0));
    CHECK_FALSE(delay->accepts(2));

    // Registered as an instruction only
    CHECK_FALSE(JunoSTL::find(Qualifiers::GAME, "delay", Operations::EXPRESSION)
                    .has_value());
    // Wrong qualifier
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::MATH, "delay", Operations::INSTRUCTION)
            .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::GAME, "noSuchFunction",
                              Operations::INSTRUCTION)
                    .has_value());
}

TEST_CASE("STL - qualifier strings and aliases") {
    CHECK(JunoSTL::qualifierFromString("String") == Qualifiers::STRINGS);
    CHECK(JunoSTL::qualifierFromString("Strings") == Qualifiers::STRINGS);
    CHECK(JunoSTL::qualifierFromString("") == Qualifiers::COMMON);
    CHECK(JunoSTL::qualifierFromString("Unknown") == Qualifiers::COMMON);
    CHECK(JunoSTL::qualifierToString(Qualifiers::STRINGS) == "Strings");
    CHECK(JunoSTL::qualifierToString(Qualifiers::COMMON) == "Common");

    auto join = JunoSTL::find("String", "join", Operations::EXPRESSION);
    REQUIRE(join.has_value());
    CHECK(join->accepts(2));
    CHECK(join->accepts(5));
    CHECK_FALSE(join->accepts(1));
}

TEST_CASE("STL - Game localLog is an instruction") {
    auto localLog =
        JunoSTL::find(Qualifiers::GAME, "localLog", Operations::INSTRUCTION);
    REQUIRE(localLog.has_value());
    CHECK(localLog->accepts(1));
    CHECK_FALSE(localLog->accepts(0));
    CHECK_FALSE(localLog->accepts(2));
    CHECK_FALSE(JunoSTL::find(Qualifiers::GAME, "localLog",
                              Operations::EXPRESSION)
                    .has_value());
}

TEST_CASE("STL - instruction and expression overloads") {
    // Input.throttle(x) sets the throttle, Input.throttle() reads it
    auto setThrottle =
        JunoSTL::find(Qualifiers::INPUT, "throttle", Operations::INSTRUCTION);
    REQUIRE(setThrottle.has_value());
    CHECK(setThrottle->accepts(1));
    CHECK_FALSE(setThrottle->accepts(0));

    auto getThrottle =
        JunoSTL::find(Qualifiers::INPUT, "throttle", Operations::EXPRESSION);
    REQUIRE(getThrottle.has_value());
    CHECK(getThrottle->accepts(0));
    CHECK_FALSE(getThrottle->accepts(1));

    // Part.name(partID, newName) renames, Part.name(id) reads
    auto renamePart =
        JunoSTL::find(Qualifiers::PART, "name", Operations::INSTRUCTION);
    REQUIRE(renamePart.has_value());
    CHECK(renamePart->accepts(2));

    auto readPartName =
        JunoSTL::find(Qualifiers::PART, "name", Operations::EXPRESSION);
    REQUIRE(readPartName.has_value());
    CHECK(readPartName->accepts(1));
}

TEST_CASE("STL - arity ranges") {
    // Camera.targetOffset(vector) or Camera.targetOffset(x, y, z)
    auto targetOffset = JunoSTL::find(Qualifiers::CAMERA, "targetOffset",
                                      Operations::INSTRUCTION);
    REQUIRE(targetOffset.has_value());
    CHECK(targetOffset->accepts(1));
    CHECK_FALSE(targetOffset->accepts(2));
    CHECK(targetOffset->accepts(3));

    // Craft.name() and Craft.name(id)
    auto craftName =
        JunoSTL::find(Qualifiers::CRAFT, "name", Operations::EXPRESSION);
    REQUIRE(craftName.has_value());
    CHECK(craftName->accepts(0));
    CHECK(craftName->accepts(1));
    CHECK_FALSE(craftName->accepts(2));

    // Lists.insert(ident, value, ...) — variadic, at least 2 arguments
    auto insert =
        JunoSTL::find(Qualifiers::LISTS, "insert", Operations::INSTRUCTION);
    REQUIRE(insert.has_value());
    CHECK_FALSE(insert->accepts(1));
    CHECK(insert->accepts(2));
    CHECK(insert->accepts(3));
    CHECK(insert->accepts(4));
    CHECK(insert->accepts(5));

    // Variadic: String.format(string, values...)
    auto format =
        JunoSTL::find(Qualifiers::STRINGS, "format", Operations::EXPRESSION);
    REQUIRE(format.has_value());
    CHECK(format->accepts(1));
    CHECK(format->accepts(9));
}

TEST_CASE("STL - zero-argument getters") {
    auto vecX =
        JunoSTL::find(Qualifiers::VECTOR, "vecX", Operations::EXPRESSION);
    REQUIRE(vecX.has_value());
    CHECK(vecX->accepts(1));
    CHECK_FALSE(vecX->accepts(0));

    auto altitude =
        JunoSTL::find(Qualifiers::ALTITUDE, "getAGL", Operations::EXPRESSION);
    REQUIRE(altitude.has_value());
    CHECK(altitude->accepts(0));

    auto lockPrograde = JunoSTL::find(Qualifiers::CRAFT, "lockPrograde",
                                      Operations::INSTRUCTION);
    REQUIRE(lockPrograde.has_value());
    CHECK(lockPrograde->accepts(0));
}

TEST_CASE("STL - arity descriptions") {
    auto beep =
        JunoSTL::find(Qualifiers::GAME, "beep", Operations::INSTRUCTION);
    REQUIRE(beep.has_value());
    CHECK(beep->describeArities() == "3 arguments");

    auto delay =
        JunoSTL::find(Qualifiers::GAME, "delay", Operations::INSTRUCTION);
    REQUIRE(delay.has_value());
    CHECK(delay->describeArities() == "1 argument");

    auto join =
        JunoSTL::find(Qualifiers::STRINGS, "join", Operations::EXPRESSION);
    REQUIRE(join.has_value());
    CHECK(join->describeArities() == "at least 2 arguments");

    auto targetOffset = JunoSTL::find(Qualifiers::CAMERA, "targetOffset",
                                      Operations::INSTRUCTION);
    REQUIRE(targetOffset.has_value());
    CHECK(targetOffset->describeArities() == "1 argument or 3 arguments");

    auto insert =
        JunoSTL::find(Qualifiers::LISTS, "insert", Operations::INSTRUCTION);
    REQUIRE(insert.has_value());
    CHECK(insert->describeArities() == "at least 2 arguments");
}

TEST_CASE("STL - doc entries") {
    // Game.frequencyOf is an expression
    CHECK(JunoSTL::find(Qualifiers::GAME, "frequencyOf", Operations::EXPRESSION)
              .has_value());
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::GAME, "frequencyOf", Operations::INSTRUCTION)
            .has_value());

    // Game.funk lives under Game now
    CHECK(JunoSTL::find(Qualifiers::GAME, "funk", Operations::EXPRESSION)
              .has_value());

    // Craft stage/stats live under Misc now
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::CRAFT, "currentStage", Operations::EXPRESSION)
            .has_value());
    CHECK(JunoSTL::find(Qualifiers::MISC, "stage", Operations::EXPRESSION)
              .has_value());
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::CRAFT, "boundMin", Operations::EXPRESSION)
            .has_value());
    CHECK(JunoSTL::find(Qualifiers::CRAFT, "boundingBoxMin",
                        Operations::EXPRESSION)
              .has_value());

    // Planet ap/pe replace the longer names
    CHECK(JunoSTL::find(Qualifiers::PLANET, "ap", Operations::EXPRESSION)
              .has_value());
    CHECK(JunoSTL::find(Qualifiers::PLANET, "pe", Operations::EXPRESSION)
              .has_value());
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::PLANET, "apoapsis", Operations::EXPRESSION)
            .has_value());
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::PLANET, "orbitAp", Operations::EXPRESSION)
            .has_value());

    // Speak and the sine helpers are instructions only
    CHECK(JunoSTL::find(Qualifiers::GAME, "speak", Operations::INSTRUCTION)
              .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::GAME, "speak",
                              Operations::EXPRESSION)
                    .has_value());
    CHECK(JunoSTL::find(Qualifiers::GAME, "sineBeep", Operations::INSTRUCTION)
              .has_value());
    CHECK(JunoSTL::find(Qualifiers::GAME, "sineNoise",
                        Operations::INSTRUCTION)
              .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::GAME, "sineBeep",
                              Operations::EXPRESSION)
                    .has_value());

    // Friendly formatting is split by unit
    CHECK(JunoSTL::find(Qualifiers::STRINGS, "friendlyMass",
                        Operations::EXPRESSION)
              .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::STRINGS, "friendly",
                              Operations::EXPRESSION)
                    .has_value());

    // Time modes are zero-argument instructions, including Warp3-9
    CHECK(JunoSTL::find(Qualifiers::GAME, "setTimeModeWarp3",
                        Operations::INSTRUCTION)
              .has_value());
    CHECK(JunoSTL::find(Qualifiers::GAME, "setTimeModeWarp9",
                        Operations::INSTRUCTION)
              .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::GAME, "timeMode",
                              Operations::INSTRUCTION)
                    .has_value());

    // Part.fuelTransfer replaces drainFuel/fillFuel, detach is explode
    CHECK(JunoSTL::find(Qualifiers::PART, "fuelTransfer",
                        Operations::INSTRUCTION)
              .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::PART, "drainFuel",
                              Operations::INSTRUCTION)
                    .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::PART, "fillFuel",
                              Operations::INSTRUCTION)
                    .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::PART, "detach",
                              Operations::INSTRUCTION)
                    .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::PART, "unfocus",
                              Operations::INSTRUCTION)
                    .has_value());

    // List expressions are qualified
    CHECK(JunoSTL::find(Qualifiers::LISTS, "length", Operations::EXPRESSION)
              .has_value());
    CHECK(JunoSTL::find(Qualifiers::LISTS, "idxOf", Operations::EXPRESSION)
              .has_value());

    // Events - variables
    CHECK(
        JunoSTL::find(Qualifiers::INPUT, "setVariable", Operations::INSTRUCTION)
            .has_value());
}

TEST_CASE("STL - Socket functions are instructions") {
    auto start =
        JunoSTL::find(Qualifiers::SOCKET, "start", Operations::INSTRUCTION);
    REQUIRE(start.has_value());
    CHECK(start->accepts(2));
    CHECK_FALSE(start->accepts(1));
    CHECK_FALSE(start->accepts(3));

    auto send =
        JunoSTL::find(Qualifiers::SOCKET, "send", Operations::INSTRUCTION);
    REQUIRE(send.has_value());
    CHECK(send->accepts(2));
    CHECK(send->accepts(3));
    CHECK(send->accepts(4));
    CHECK_FALSE(send->accepts(1));

    auto stop =
        JunoSTL::find(Qualifiers::SOCKET, "stop", Operations::INSTRUCTION);
    REQUIRE(stop.has_value());
    CHECK(stop->accepts(1));
    CHECK_FALSE(stop->accepts(0));
    CHECK_FALSE(stop->accepts(2));

    // Socket functions are not registered as expressions
    CHECK_FALSE(JunoSTL::find(Qualifiers::SOCKET, "start",
                              Operations::EXPRESSION)
                    .has_value());
    CHECK_FALSE(JunoSTL::find(Qualifiers::SOCKET, "stop",
                              Operations::EXPRESSION)
                    .has_value());
}

TEST_CASE("STL - Socket qualifier string") {
    CHECK(JunoSTL::qualifierFromString("Socket") == Qualifiers::SOCKET);
    CHECK(JunoSTL::qualifierToString(Qualifiers::SOCKET) == "Socket");
}

TEST_CASE("STL - qualifier lookup and listing") {
    CHECK(JunoSTL::tryQualifierFromString("Game") == Qualifiers::GAME);
    CHECK(JunoSTL::tryQualifierFromString("String") == Qualifiers::STRINGS);
    CHECK(JunoSTL::tryQualifierFromString("") == Qualifiers::COMMON);
    CHECK_FALSE(JunoSTL::tryQualifierFromString("Unknown").has_value());

    auto all = JunoSTL::qualifiers();
    CHECK(std::find(all.begin(), all.end(), Qualifiers::GAME) != all.end());
    CHECK(std::find(all.begin(), all.end(), Qualifiers::SOCKET) != all.end());
    CHECK(std::find(all.begin(), all.end(), Qualifiers::COMMON) != all.end());
}

TEST_CASE("STL - qualifier metadata wiring") {
    for (const auto &info : JunoPL::qualifiers()) {
        CHECK(JunoSTL::tryQualifierFromString(std::string(info.name)) ==
              info.id);
        if (!info.isAlias) {
            CHECK(JunoSTL::qualifierToString(info.id) == info.name);
        }
    }

    CHECK(JunoSTL::requiresSocketsMod(Qualifiers::SOCKET));
    CHECK_FALSE(JunoSTL::requiresSocketsMod(Qualifiers::GAME));
    CHECK_FALSE(JunoSTL::requiresSocketsMod(Qualifiers::STRINGS));
    CHECK_FALSE(JunoSTL::requiresSocketsMod(Qualifiers::COMMON));
}

TEST_CASE("STL - function listing for completion") {
    auto instructions =
        JunoSTL::functions(Qualifiers::GAME, Operations::INSTRUCTION);
    REQUIRE(!instructions.empty());
    bool hasDelay = false;
    bool hasBeep = false;
    bool hasFrequencyOf = false;
    for (const auto &function : instructions) {
        CHECK(function.qualifier == Qualifiers::GAME);
        CHECK(function.operation == Operations::INSTRUCTION);
        if (function.identifier == "delay") {
            hasDelay = true;
        }
        if (function.identifier == "beep") {
            hasBeep = true;
        }
        if (function.identifier == "frequencyOf") {
            hasFrequencyOf = true;
        }
    }
    CHECK(hasDelay);
    CHECK(hasBeep);
    CHECK_FALSE(hasFrequencyOf);
    CHECK(std::is_sorted(
        instructions.begin(), instructions.end(),
        [](const FunctionInfo &a, const FunctionInfo &b) {
            return a.identifier < b.identifier;
        }));

    auto expressions =
        JunoSTL::functions(Qualifiers::GAME, Operations::EXPRESSION);
    CHECK(std::any_of(expressions.begin(), expressions.end(),
                      [](const FunctionInfo &function) {
                          return function.identifier == "frequencyOf";
                      }));
    CHECK_FALSE(std::any_of(expressions.begin(), expressions.end(),
                            [](const FunctionInfo &function) {
                                return function.identifier == "delay";
                            }));

    auto all = JunoSTL::functions(Qualifiers::GAME);
    CHECK(std::any_of(all.begin(), all.end(),
                      [](const FunctionInfo &function) {
                          return function.identifier == "delay" &&
                                 function.operation ==
                                     Operations::INSTRUCTION;
                      }));
    CHECK(std::any_of(
        all.begin(), all.end(), [](const FunctionInfo &function) {
            return function.identifier == "frequencyOf" &&
                   function.operation == Operations::EXPRESSION;
        }));
    CHECK(JunoSTL::functions(Qualifiers::COMMON, Operations::INSTRUCTION)
              .empty());
}

TEST_CASE("STL - signatures and metadata") {
    auto delay =
        JunoSTL::find(Qualifiers::GAME, "delay", Operations::INSTRUCTION);
    REQUIRE(delay.has_value());
    CHECK(delay->docs == "Pauses the program for the specified duration.");
    REQUIRE(delay->signatures.size() == 1);
    const auto &seconds = delay->signatures.front();
    CHECK_FALSE(seconds.variadic);
    REQUIRE(seconds.parameters.size() == 1);
    CHECK(seconds.parameters.front().name == "seconds");
    CHECK(seconds.parameters.front().docs == "Duration in seconds.");

    auto delaySignature = JunoSTL::signatureFor(
        Qualifiers::GAME, "delay", Operations::INSTRUCTION, 1);
    REQUIRE(delaySignature.has_value());
    CHECK(delaySignature->parameters.size() == 1);
    CHECK_FALSE(JunoSTL::signatureFor(Qualifiers::GAME, "delay",
                                      Operations::INSTRUCTION, 2)
                    .has_value());

    auto joinSignature =
        JunoSTL::signatureFor("String", "join", Operations::EXPRESSION, 4);
    REQUIRE(joinSignature.has_value());
    CHECK(joinSignature->variadic);
    CHECK(joinSignature->parameters.size() == 2);
    CHECK_FALSE(JunoSTL::signatureFor("Unknown", "join",
                                      Operations::EXPRESSION, 2)
                    .has_value());

    auto targetOffset = JunoSTL::find(Qualifiers::CAMERA, "targetOffset",
                                      Operations::INSTRUCTION);
    REQUIRE(targetOffset.has_value());
    CHECK(targetOffset->signatures.size() == 2);
    auto targetOne =
        JunoSTL::signatureFor(Qualifiers::CAMERA, "targetOffset",
                              Operations::INSTRUCTION, 1);
    REQUIRE(targetOne.has_value());
    CHECK(targetOne->parameters.size() == 1);
    auto targetThree =
        JunoSTL::signatureFor(Qualifiers::CAMERA, "targetOffset",
                              Operations::INSTRUCTION, 3);
    REQUIRE(targetThree.has_value());
    CHECK(targetThree->parameters.size() == 3);
    CHECK_FALSE(JunoSTL::signatureFor(Qualifiers::CAMERA, "targetOffset",
                                      Operations::INSTRUCTION, 2)
                    .has_value());
}

TEST_CASE("STL - config-aware Socket filtering") {
    CHECK(JunoSTL::isQualifierAvailable(Qualifiers::SOCKET, false) == false);
    CHECK(JunoSTL::isQualifierAvailable(Qualifiers::SOCKET, true));
    CHECK(JunoSTL::isQualifierAvailable(Qualifiers::GAME, false));
    CHECK(JunoSTL::isQualifierAvailable("Socket", false) == false);
    CHECK(JunoSTL::isQualifierAvailable("Socket", true));
    CHECK(JunoSTL::isQualifierAvailable("Game", false));
    CHECK_FALSE(JunoSTL::isQualifierAvailable("Unknown", true));

    const auto disabledQualifiers = JunoSTL::qualifiers(false);
    CHECK(std::find(disabledQualifiers.begin(), disabledQualifiers.end(),
                    Qualifiers::SOCKET) == disabledQualifiers.end());
    CHECK(std::find(disabledQualifiers.begin(), disabledQualifiers.end(),
                    Qualifiers::GAME) != disabledQualifiers.end());
    const auto enabledQualifiers = JunoSTL::qualifiers(true);
    CHECK(std::find(enabledQualifiers.begin(), enabledQualifiers.end(),
                    Qualifiers::SOCKET) != enabledQualifiers.end());

    CHECK_FALSE(JunoSTL::find(Qualifiers::SOCKET, "start", false).has_value());
    CHECK_FALSE(JunoSTL::find("Socket", "start", false).has_value());
    CHECK_FALSE(
        JunoSTL::find(Qualifiers::SOCKET, "start", Operations::INSTRUCTION,
                      false)
            .has_value());
    CHECK_FALSE(
        JunoSTL::find("Socket", "start", Operations::INSTRUCTION, false)
            .has_value());
    CHECK(JunoSTL::find(Qualifiers::SOCKET, "start", true).has_value());
    CHECK(JunoSTL::find("Socket", "start", true).has_value());
    CHECK(JunoSTL::find(Qualifiers::SOCKET, "start",
                        Operations::INSTRUCTION, true)
              .has_value());
    CHECK(JunoSTL::find("Socket", "start", Operations::INSTRUCTION, true)
              .has_value());
    CHECK(JunoSTL::find(Qualifiers::GAME, "delay", Operations::INSTRUCTION,
                        false)
              .has_value());

    CHECK(JunoSTL::functions(Qualifiers::SOCKET, Operations::INSTRUCTION,
                             false)
              .empty());
    CHECK(JunoSTL::functions(Qualifiers::SOCKET, false).empty());
    CHECK_FALSE(JunoSTL::functions(Qualifiers::SOCKET,
                                   Operations::INSTRUCTION, true)
                    .empty());
    CHECK_FALSE(JunoSTL::functions(Qualifiers::SOCKET, true).empty());
    CHECK_FALSE(JunoSTL::functions(Qualifiers::GAME,
                                   Operations::INSTRUCTION, false)
                    .empty());

    CHECK_FALSE(JunoSTL::signatureFor(Qualifiers::SOCKET, "start",
                                      Operations::INSTRUCTION, 2, false)
                    .has_value());
    CHECK_FALSE(JunoSTL::signatureFor("Socket", "start",
                                      Operations::INSTRUCTION, 2, false)
                    .has_value());
    CHECK(JunoSTL::signatureFor(Qualifiers::SOCKET, "start",
                                Operations::INSTRUCTION, 2, true)
              .has_value());
    CHECK(JunoSTL::signatureFor("Socket", "start", Operations::INSTRUCTION, 2,
                                true)
              .has_value());
    CHECK(JunoSTL::signatureFor(Qualifiers::GAME, "delay",
                                Operations::INSTRUCTION, 1, false)
              .has_value());
}
