#include "doctest.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

import junopl.diagnostics.diagnostic;
import junopl.diagnostics.sourcefile;
import junopl.filesystemsource;
import junopl.moduleloader;
import junopl.overlaysource;
import junopl.parser.nodes;
import junopl.parser.nodes.statements;

namespace fs = std::filesystem;

namespace {

class TempDir {
  public:
    TempDir() {
        const auto stamp =
            std::chrono::steady_clock::now().time_since_epoch().count();
        mPath = fs::temp_directory_path() /
                ("juno-pl-module-loader-" + std::to_string(stamp));
        fs::create_directories(mPath);
    }

    ~TempDir() {
        std::error_code ec;
        fs::remove_all(mPath, ec);
    }

    const fs::path &path() const { return mPath; }

    fs::path write(const std::string &name, std::string_view contents) const {
        const fs::path file = mPath / name;
        std::ofstream out(file, std::ios::binary);
        out << contents;
        return file;
    }

  private:
    fs::path mPath;
};

bool hasRootVariable(const JunoPL::RootNode &root, const std::string &name) {
    for (const auto &node : root.body) {
        if (const auto *var = std::get_if<JunoPL::VarDeclaration>(&node)) {
            if (var->identifier == name) {
                return true;
            }
        }
    }
    return false;
}

bool hasEventVariable(const JunoPL::RootNode &root, const std::string &name) {
    for (const auto &node : root.body) {
        const auto *event = std::get_if<JunoPL::EventNode>(&node);
        if (!event) {
            continue;
        }
        for (const auto &stmt : event->body.body) {
            if (!stmt) {
                continue;
            }
            if (const auto *var =
                    std::get_if<JunoPL::VarDeclaration>(&stmt->statement)) {
                if (var->identifier == name) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

TEST_CASE("ModuleLoader returns files and no diagnostics on success") {
    TempDir dir;
    const fs::path entry = dir.write(
        "main.juno", "program main; import \"util.juno\"; var x = 1;\n");
    dir.write("util.juno", "program util; var u = 2;\n");

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    CHECK(result.diagnostics.empty());
    CHECK(result.root->programName == "main");
    CHECK(hasRootVariable(*result.root, "x"));
    CHECK(hasRootVariable(*result.root, "u"));

    REQUIRE(result.files.size() == 2);
    CHECK(result.files[0].path.filename() == "main.juno");
    CHECK(result.files[0].sourceLines.size() == 1);
    CHECK(result.files[1].path.filename() == "util.juno");
    CHECK(result.files[1].sourceLines ==
          std::vector<std::string>{"program util; var u = 2;"});

    REQUIRE(result.imports.size() == 1);
    const auto &edge = result.imports[0];
    CHECK(edge.fromFileId == 0);
    CHECK(edge.targetFileId == 1);
    CHECK(edge.path == "util.juno");
    CHECK(edge.loc.fileId == 0);
    CHECK(edge.loc.line == 0);
}

TEST_CASE("ModuleLoader keeps the partial AST when parsing fails") {
    TempDir dir;
    const fs::path entry = dir.write(
        "main.juno", "program test; on start() { var x = ; var y = 2; }\n");

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    CHECK_FALSE(result.diagnostics.empty());
    for (const auto &diagnostic : result.diagnostics) {
        CHECK(diagnostic.severity == JunoPL::Diagnostic::Severity::Error);
        CHECK(diagnostic.fileId == 0);
    }
    REQUIRE(result.files.size() == 1);
    CHECK(result.files[0].sourceLines.size() == 1);
    CHECK(hasEventVariable(*result.root, "y"));
}

TEST_CASE("ModuleLoader keeps the partial AST when lexing fails") {
    TempDir dir;
    const fs::path entry = dir.write(
        "main.juno", "program test; on start() { var x = 1; @ var y = 2; }\n");

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    REQUIRE_FALSE(result.diagnostics.empty());
    CHECK(hasEventVariable(*result.root, "y"));
    CHECK(result.diagnostics[0].message.find("Invalid character") !=
          std::string::npos);
    CHECK(result.diagnostics[0].fileId == 0);
}

TEST_CASE("ModuleLoader continues after a missing import") {
    TempDir dir;
    const fs::path entry =
        dir.write("main.juno", "program test;\nimport \"missing.juno\";\n"
                               "import \"good.juno\";\nvar x = 1;\n");
    dir.write("good.juno", "program good; var good = 2;\n");

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    CHECK(hasRootVariable(*result.root, "x"));
    CHECK(hasRootVariable(*result.root, "good"));
    REQUIRE(result.files.size() == 3);
    CHECK(result.files[1].path.filename() == "missing.juno");
    CHECK(result.files[1].sourceLines.empty());
    CHECK(result.files[2].path.filename() == "good.juno");

    REQUIRE(result.imports.size() == 2);
    CHECK(result.imports[0].fromFileId == 0);
    CHECK(result.imports[0].targetFileId == 1);
    CHECK(result.imports[0].path == "missing.juno");
    CHECK(result.imports[1].fromFileId == 0);
    CHECK(result.imports[1].targetFileId == 2);
    CHECK(result.imports[1].path == "good.juno");

    bool foundAccessError = false;
    for (const auto &diagnostic : result.diagnostics) {
        if (diagnostic.message.find("cannot access file") !=
            std::string::npos) {
            foundAccessError = true;
            CHECK(diagnostic.fileId == 1);
            CHECK(diagnostic.severity == JunoPL::Diagnostic::Severity::Error);
        }
    }
    CHECK(foundAccessError);
}

TEST_CASE("ModuleLoader continues after an imported module has errors") {
    TempDir dir;
    const fs::path entry =
        dir.write("main.juno", "program test; import \"bad.juno\"; "
                               "import \"good.juno\"; var x = 1;\n");
    dir.write("bad.juno", "program bad; on start() { var x = ; }\n");
    dir.write("good.juno", "program good; var good = 2;\n");

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    CHECK(hasRootVariable(*result.root, "x"));
    CHECK(hasRootVariable(*result.root, "good"));
    REQUIRE(result.files.size() == 3);

    bool foundBadDiagnostic = false;
    for (const auto &diagnostic : result.diagnostics) {
        if (diagnostic.fileId == 1) {
            foundBadDiagnostic = true;
            CHECK(diagnostic.message.find("Unexpected token") !=
                  std::string::npos);
        }
    }
    CHECK(foundBadDiagnostic);
}

TEST_CASE("ModuleLoader records an import cycle and still merges the root") {
    TempDir dir;
    const fs::path entry =
        dir.write("a.juno", "program a; import \"b.juno\"; var ax = 1;\n");
    dir.write("b.juno", "program b; import \"a.juno\"; var bx = 2;\n");

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    CHECK(hasRootVariable(*result.root, "ax"));
    CHECK(hasRootVariable(*result.root, "bx"));
    REQUIRE(result.files.size() == 2);

    REQUIRE(result.imports.size() == 2);
    CHECK(result.imports[0].fromFileId == 0);
    CHECK(result.imports[0].targetFileId == 1);
    CHECK(result.imports[1].fromFileId == 1);
    CHECK(result.imports[1].targetFileId == 0);
    CHECK(result.imports[1].loc.fileId == 1);

    bool foundCycle = false;
    for (const auto &diagnostic : result.diagnostics) {
        if (diagnostic.message.find("import cycle") != std::string::npos) {
            foundCycle = true;
            CHECK(diagnostic.fileId == 1);
            CHECK(diagnostic.loc.isValid());
        }
    }
    CHECK(foundCycle);
}

TEST_CASE("ModuleLoader reads overlaid and overlay-only modules") {
    TempDir dir;
    const fs::path entry =
        dir.write("main.juno", "program main; import \"util.juno\"; import "
                               "\"fresh.juno\"; var x = 1;\n");
    const fs::path util =
        dir.write("util.juno", "program util; var onDisk = 2;\n");
    const fs::path fresh = dir.path() / "fresh.juno";

    JunoPL::FileSystemSource disk;
    JunoPL::OverlaySource sources(disk);
    sources.setText(util, "program util; var fromOverlay = 3;\n");
    sources.setText(fresh, "program fresh; var freshVar = 4;\n");

    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    REQUIRE(result.root);
    CHECK(result.diagnostics.empty());
    CHECK(hasRootVariable(*result.root, "fromOverlay"));
    CHECK(hasRootVariable(*result.root, "freshVar"));
    CHECK_FALSE(hasRootVariable(*result.root, "onDisk"));
    REQUIRE(result.files.size() == 3);
    CHECK(result.files[1].sourceLines ==
          std::vector<std::string>{"program util; var fromOverlay = 3;"});
    CHECK(result.files[2].sourceLines ==
          std::vector<std::string>{"program fresh; var freshVar = 4;"});
}

TEST_CASE("ModuleLoader reports a missing entry file in the result") {
    TempDir dir;
    const fs::path entry = dir.path() / "missing.juno";

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    const auto result = loader.load(entry);

    CHECK_FALSE(result.root);
    REQUIRE(result.files.size() == 1);
    CHECK(result.files[0].path.filename() == "missing.juno");
    REQUIRE(result.diagnostics.size() == 1);
    CHECK(result.diagnostics[0].fileId == 0);
    CHECK(result.diagnostics[0].severity ==
          JunoPL::Diagnostic::Severity::Error);
    CHECK(result.diagnostics[0].message.find("cannot access file") !=
          std::string::npos);
}
