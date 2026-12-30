add_subdirectory(doctest)

add_executable(juno-pl-tests)
target_sources(juno-pl-tests PRIVATE 
doctest_main.cpp
Lexer-tests.cpp
Metadata-tests.cpp
StandardLibrary-tests.cpp
SemanticAnalyzer-tests.cpp
Config-tests.cpp
Compiler-tests.cpp
CompilerXML-tests.cpp
ProjectGenerator-tests.cpp
Diagnostic-tests.cpp
ModuleLoader-tests.cpp
PositionConverter-tests.cpp)
target_compile_features(juno-pl-tests PRIVATE cxx_std_23)
target_link_libraries(juno-pl-tests doctest juno-pl-lexer juno-pl-metadata juno-pl-parser juno-pl-stl juno-pl-semantic-analyzer juno-pl-config juno-pl-compiler juno-pl-projectgenerator juno-pl-diagnostics juno-pl-lsp-position juno-pl-module-loader)
add_subdirectory(parser)

add_test(NAME juno-pl-tests COMMAND juno-pl-tests)
set_tests_properties(juno-pl-tests PROPERTIES TIMEOUT 120)