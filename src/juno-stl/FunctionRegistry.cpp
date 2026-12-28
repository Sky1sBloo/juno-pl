module;
#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>
module junopl.stl;
import junopl.stl.functionsignature;
namespace JunoPL {
const std::map<std::pair<FunctionInfo::Qualifiers, std::string>,
               std::vector<FunctionInfo>>
    JunoSTL::mRegistry = [] {
        using Qualifiers = FunctionInfo::Qualifiers;
        using Operations = FunctionInfo::Operations;
        std::map<std::pair<Qualifiers, std::string>, std::vector<FunctionInfo>>
            registry;
        auto makeSignature = [](std::size_t count, bool variadic) {
            Signature signature;
            signature.parameters.resize(count);
            signature.variadic = variadic;
            return signature;
        };
        auto fixed = [&makeSignature](std::size_t count) {
            return makeSignature(count, false);
        };
        auto variadic = [&makeSignature](std::size_t count) {
            return makeSignature(count, true);
        };
        auto sameSignature = [](const Signature &a, const Signature &b) {
            return a.variadic == b.variadic &&
                   a.parameters.size() == b.parameters.size();
        };
        auto add = [&registry,
                    &sameSignature](Qualifiers qualifier, Operations operation,
                                    std::string identifier,
                                    std::vector<Signature> signatures,
                                    std::string docs = {}) {
            auto key = std::pair{qualifier, identifier};
            auto &functions = registry[std::move(key)];
            for (auto &function : functions) {
                if (function.operation != operation) {
                    continue;
                }
                if (function.docs.empty()) {
                    function.docs = std::move(docs);
                }
                for (auto &signature : signatures) {
                    const bool duplicate = std::any_of(
                        function.signatures.begin(), function.signatures.end(),
                        [&signature,
                         &sameSignature](const Signature &existing) {
                            return sameSignature(existing, signature);
                        });
                    if (!duplicate) {
                        function.signatures.push_back(std::move(signature));
                    }
                }
                return;
            }
            functions.push_back(
                FunctionInfo{qualifier, operation, std::move(identifier),
                             std::move(docs), std::move(signatures)});
        };

        // Program Flow - instructions
        add(Qualifiers::GAME, Operations::INSTRUCTION, "delay",
            {Signature{{{"seconds", "Duration in seconds."}}}},
            "Pauses the program for the specified duration.");
        add(Qualifiers::GAME, Operations::INSTRUCTION, "delayUntil",
            {fixed(1)});

        // Operators - math expressions
        add(Qualifiers::MATH, Operations::EXPRESSION, "random", {fixed(2)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "min", {fixed(2)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "max", {fixed(2)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "not", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "abs", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "floor", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "ceil", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "round", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "sqrt", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "sin", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "cos", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "tan", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "asin", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "acos", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "atan", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "ln", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "log", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "deg2rad", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "rad2deg", {fixed(1)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "atan2", {fixed(2)});
        add(Qualifiers::MATH, Operations::EXPRESSION, "pow", {fixed(2)});
        // Escape hatch for Vizzy's evaluate-expression block
        add(Qualifiers::MATH, Operations::EXPRESSION, "evaluate", {fixed(1)});

        // Operators - string expressions (String. and Strings. both work)
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "join", {variadic(2)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "lengthOf",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "letterOf",
            {fixed(2)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "substr", {fixed(3)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "strContains",
            {fixed(2)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "format",
            {variadic(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyAcceleration",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION,
            "friendlyAngularVelocity", {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyCoordinate",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyDensity",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyDistance",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyEnergy",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyForce",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyIsp",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyMass",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyPower",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyPressure",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyTemperature",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyTime",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyDate",
            {fixed(1)});
        add(Qualifiers::STRINGS, Operations::EXPRESSION, "friendlyVelocity",
            {fixed(1)});

        // Operators - vector expressions
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "vec", {fixed(3)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "vecLength",
            {fixed(1)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "vecX", {fixed(1)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "vecY", {fixed(1)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "vecZ", {fixed(1)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "normalize",
            {fixed(1)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "angle", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "clamp", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "cross", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "dot", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "dist", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "min", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "max", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "project", {fixed(2)});
        add(Qualifiers::VECTOR, Operations::EXPRESSION, "scale", {fixed(2)});

        // Operators - Game.funk
        add(Qualifiers::GAME, Operations::EXPRESSION, "funk", {fixed(1)});

        // Craft Instructions - input instructions
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "throttle", {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "pitch", {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "roll", {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "yaw", {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "brake", {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "slider", {fixed(2)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "translateForward",
            {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "translateRight",
            {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "translateUp",
            {fixed(1)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "activationGroup",
            {fixed(2)});
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "translationMode",
            {fixed(1)});

        // Craft Instructions - craft state
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "pitchTo", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "headingTo",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "setTarget",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockPrograde",
            {fixed(0)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockRetrograde",
            {fixed(0)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockNone", {fixed(0)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockTarget",
            {fixed(0)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockBurnNode",
            {fixed(0)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockCurrent",
            {fixed(0)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "lockVector",
            {fixed(3)});
        add(Qualifiers::CRAFT, Operations::INSTRUCTION, "activateStage",
            {fixed(0)});

        // Craft Instructions - part control
        add(Qualifiers::PART, Operations::INSTRUCTION, "activate", {fixed(2)});
        add(Qualifiers::PART, Operations::INSTRUCTION, "focus", {fixed(2)});
        add(Qualifiers::PART, Operations::INSTRUCTION, "name", {fixed(2)});
        add(Qualifiers::PART, Operations::INSTRUCTION, "explode",
            {fixed(1), fixed(2)});
        add(Qualifiers::PART, Operations::INSTRUCTION, "fuelTransfer",
            {fixed(2)});

        // Craft Instructions - game actions
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeNormal",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModePaused",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeSlowMotion",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeFastForward",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp1",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp2",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp3",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp4",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp5",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp6",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp7",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp8",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp9",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "setTimeModeWarp10",
            {fixed(0)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "switchToCraft",
            {fixed(1)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "beep", {fixed(3)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "sineBeep", {fixed(3)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "sineTriangle",
            {fixed(3)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "sineSaw", {fixed(3)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "sineSquare",
            {fixed(3)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "sineNoise", {fixed(3)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "flightLog",
            {fixed(1), fixed(2)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "localLog", {fixed(1)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "display", {fixed(1)});
        add(Qualifiers::GAME, Operations::INSTRUCTION, "speak", {fixed(3)});
        add(Qualifiers::GAME, Operations::EXPRESSION, "frequencyOf",
            {fixed(2)});

        // Craft Instructions - camera controls
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "zoom", {fixed(1)});
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "xRotation",
            {fixed(1)});
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "yRotation",
            {fixed(1)});
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "tilt", {fixed(1)});
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "mode", {fixed(1)});
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "modeIndex",
            {fixed(1)});
        add(Qualifiers::CAMERA, Operations::INSTRUCTION, "targetOffset",
            {fixed(1), fixed(3)});

        // Craft Information - expressions
        add(Qualifiers::ALTITUDE, Operations::EXPRESSION, "getAGL", {fixed(0)});
        add(Qualifiers::ALTITUDE, Operations::EXPRESSION, "getASL", {fixed(0)});
        add(Qualifiers::ALTITUDE, Operations::EXPRESSION, "getASF", {fixed(0)});

        add(Qualifiers::ORBIT, Operations::EXPRESSION, "ap", {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "pe", {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "timeToAp", {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "timeToPe", {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "eccentricity",
            {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "inclination",
            {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "period", {fixed(0)});
        add(Qualifiers::ORBIT, Operations::EXPRESSION, "planetName",
            {fixed(0)});

        add(Qualifiers::ATMOSPHERE, Operations::EXPRESSION, "density",
            {fixed(0)});
        add(Qualifiers::ATMOSPHERE, Operations::EXPRESSION, "pressure",
            {fixed(0)});
        add(Qualifiers::ATMOSPHERE, Operations::EXPRESSION, "speedOfSound",
            {fixed(0)});
        add(Qualifiers::ATMOSPHERE, Operations::EXPRESSION, "temperature",
            {fixed(0)});
        add(Qualifiers::ATMOSPHERE, Operations::EXPRESSION, "elements",
            {fixed(0)});
        add(Qualifiers::ATMOSPHERE, Operations::EXPRESSION, "composition",
            {fixed(0)});

        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "engineThrust",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "mass",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "dryMass",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "fuelMass",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "maxEngineThrust",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "twr", {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "currentISP",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "stageDeltaV",
            {fixed(0)});
        add(Qualifiers::PERFORMANCE, Operations::EXPRESSION, "stageBurnTime",
            {fixed(0)});

        add(Qualifiers::FUEL, Operations::EXPRESSION, "battery", {fixed(0)});
        add(Qualifiers::FUEL, Operations::EXPRESSION, "stageFuel", {fixed(0)});
        add(Qualifiers::FUEL, Operations::EXPRESSION, "monoProp", {fixed(0)});
        add(Qualifiers::FUEL, Operations::EXPRESSION, "totalFuel", {fixed(0)});

        add(Qualifiers::TERRAIN, Operations::EXPRESSION, "height", {fixed(1)});
        add(Qualifiers::TERRAIN, Operations::EXPRESSION, "color", {fixed(1)});

        add(Qualifiers::LISTOP, Operations::EXPRESSION, "create", {fixed(1)});
        add(Qualifiers::LISTOP, Operations::EXPRESSION, "get", {fixed(2)});
        add(Qualifiers::LISTOP, Operations::EXPRESSION, "length", {fixed(1)});
        add(Qualifiers::LISTOP, Operations::EXPRESSION, "index", {fixed(2)});

        add(Qualifiers::NAV, Operations::EXPRESSION, "position", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "target", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "heading", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "pitch", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "autopilotHeading",
            {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "autopilotPitch",
            {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "bankAngle", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "angleOfAttack",
            {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "sideSlip", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "northVector", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "eastVector", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "rollAxis", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "pitchAxis", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "yawAxis", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "craftRight", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "craftUp", {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "craftDirection",
            {fixed(0)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "toLatLongAGL",
            {fixed(1)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "toLatLongASL",
            {fixed(1)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "toPosition", {fixed(1)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "toPositionOverSea",
            {fixed(1)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "getHeightAtLatLong",
            {fixed(1)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "getColorAtLatLong",
            {fixed(1)});
        add(Qualifiers::NAV, Operations::EXPRESSION, "castRay", {fixed(2)});

        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "orbit", {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "surface",
            {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "target", {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "gravity",
            {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "drag", {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "acceleration",
            {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "angular",
            {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "lateral",
            {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "vertical",
            {fixed(0)});
        add(Qualifiers::VELOCITY, Operations::EXPRESSION, "mach", {fixed(0)});

        add(Qualifiers::TARGET, Operations::EXPRESSION, "name", {fixed(0)});
        add(Qualifiers::TARGET, Operations::EXPRESSION, "planet", {fixed(0)});

        add(Qualifiers::INPUT, Operations::EXPRESSION, "throttle", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "pitch", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "roll", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "yaw", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "brake", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "slider", {fixed(1)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "slider2", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "slider3", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "slider4", {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "translateForward",
            {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "translateRight",
            {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "translateUp",
            {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "translationMode",
            {fixed(0)});
        add(Qualifiers::INPUT, Operations::EXPRESSION, "activationGroup",
            {fixed(1)});

        add(Qualifiers::CRAFT, Operations::EXPRESSION, "name",
            {fixed(0), fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "idOf", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "isGrounded",
            {fixed(0), fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "idOf", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "position", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "velocity", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "isPlayer", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "altitude", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "isDestroyed",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "mass", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "partCount", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "planet", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "boundingBoxMin",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "boundingBoxMax",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "ap", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "pe", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "period", {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "apoapsisTime",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "periapsisTime",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "inclination",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "eccentricity",
            {fixed(1)});

        add(Qualifiers::CAMERA, Operations::EXPRESSION, "position", {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "pointing", {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "upDirection",
            {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "mode", {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "modeIndex",
            {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "rotationX",
            {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "rotationY",
            {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "tilt", {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "zoom", {fixed(0)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "soundFrequency",
            {fixed(2)});
        add(Qualifiers::CAMERA, Operations::EXPRESSION, "targetOffset",
            {fixed(0)});

        add(Qualifiers::MISC, Operations::EXPRESSION, "grounded", {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "stage", {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "numStages", {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "solarRadiation",
            {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "cameraPosition",
            {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "cameraPointing",
            {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "cameraUp", {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "pidPitch", {fixed(0)});
        add(Qualifiers::MISC, Operations::EXPRESSION, "pidRoll", {fixed(0)});

        add(Qualifiers::TIME, Operations::EXPRESSION, "sinceLaunch",
            {fixed(0)});
        add(Qualifiers::TIME, Operations::EXPRESSION, "delta", {fixed(0)});
        add(Qualifiers::TIME, Operations::EXPRESSION, "total", {fixed(0)});
        add(Qualifiers::TIME, Operations::EXPRESSION, "warpAmount", {fixed(0)});
        add(Qualifiers::TIME, Operations::EXPRESSION, "realTime", {fixed(0)});

        add(Qualifiers::PLANET, Operations::EXPRESSION, "radius", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "mass", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "atmosphereHeight",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "atmosphereElements",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "atmosphereComposition",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "soiRadius",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "solarPosition",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "childPlanets",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "crafts", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "craftID", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "parent", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "structures",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "hydrosphereElement",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "hydrosphereDensity",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "velocity", {fixed(1)});

        add(Qualifiers::PLANET, Operations::EXPRESSION, "hasTerrain",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "atmosphereDensity",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "atmosphereScale",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "soiradius",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "day", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "year", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "ap", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "pe", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "apoapsistime",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "periapsistime",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "periapsisargument",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "rightascension",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "trueanomaly",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "period", {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "inclination",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "eccentricity",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "meananomaly",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "meanmotion",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "semimajoraxis",
            {fixed(1)});
        add(Qualifiers::PLANET, Operations::EXPRESSION, "semiminoraxis",
            {fixed(1)});

        add(Qualifiers::CRAFT, Operations::EXPRESSION, "meanAnomaly",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "meanMotion",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "periapsisArgument",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "rightAscension",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "trueAnomaly",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "semiMajorAxis",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "semiMinorAxis",
            {fixed(1)});
        add(Qualifiers::CRAFT, Operations::EXPRESSION, "nameToID", {fixed(1)});

        add(Qualifiers::PART, Operations::EXPRESSION, "thisID", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "nameToID", {fixed(1)});

        add(Qualifiers::RAYCAST, Operations::EXPRESSION, "raycast", {fixed(2)});

        add(Qualifiers::PART, Operations::EXPRESSION, "idOf", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "activated", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "name", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "mass", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "dryMass", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "wetMass", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "partType", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "position", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "temperature",
            {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "drag", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "fuelTransfer",
            {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "idToName", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "minPartId", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "maxPartId", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "underwater", {fixed(1)});
        add(Qualifiers::PART, Operations::EXPRESSION, "localToPCI", {fixed(2)});
        add(Qualifiers::PART, Operations::EXPRESSION, "pciToLocal", {fixed(2)});

        // Events - variables
        add(Qualifiers::INPUT, Operations::INSTRUCTION, "setVariable",
            {fixed(2)});

        // Lists - qualified form only: Lists.insert(ident, value, ...)
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "add", {fixed(2)});
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "insert",
            {variadic(2)});
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "set", {fixed(3)});
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "remove", {fixed(2)});
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "clear", {fixed(1)});
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "sort", {fixed(1)});
        add(Qualifiers::LISTS, Operations::INSTRUCTION, "reverse", {fixed(1)});
        add(Qualifiers::LISTS, Operations::EXPRESSION, "length", {fixed(1)});
        add(Qualifiers::LISTS, Operations::EXPRESSION, "idxOf", {fixed(2)});
        add(Qualifiers::LISTS, Operations::EXPRESSION, "index", {fixed(2)});

        // Sockets service mod - instructions (only available when the
        // socketsMod config setting is enabled)
        add(Qualifiers::SOCKET, Operations::INSTRUCTION, "start", {fixed(2)});
        add(Qualifiers::SOCKET, Operations::INSTRUCTION, "send", {variadic(2)});
        add(Qualifiers::SOCKET, Operations::INSTRUCTION, "stop", {fixed(1)});

        return registry;
    }();
}