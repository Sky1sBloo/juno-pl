add_library(juno-pl-parser)
target_sources(
  juno-pl-parser
  PUBLIC
  FILE_SET CXX_MODULES FILES Parser.cppm ParserError.cppm handlers/Handler.cppm DocComments.cppm
  PRIVATE
    Parser-impl.cpp
    DocComments.cpp
    handlers/FunctionHandler-impl.cpp
    handlers/ExpressionHandler-impl.cpp
    handlers/CustomExpressionHandler-impl.cpp
    handlers/ParamHandler-impl.cpp
    handlers/ParamExprHandler-impl.cpp
    handlers/BodyHandler-impl.cpp
    handlers/EventHandler-impl.cpp
    handlers/VarDeclHandler-impl.cpp
    handlers/ListHandler-impl.cpp
    handlers/DoInstructionHandler-impl.cpp
    handlers/ConditionalStatementHandler-impl.cpp
    handlers/RepeatLoopHandler-impl.cpp
    handlers/WhileLoopHandler-impl.cpp
    handlers/ForLoopHandler-impl.cpp
    handlers/EmitEventHandler-impl.cpp)

add_subdirectory(nodes)
target_link_libraries(juno-pl-parser PRIVATE juno-pl-lexer juno-pl-parse-nodes juno-pl-diagnostics)
target_compile_features(juno-pl-parser PUBLIC cxx_std_23)
