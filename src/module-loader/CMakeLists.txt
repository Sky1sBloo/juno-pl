add_library(juno-pl-module-loader)
target_sources(juno-pl-module-loader
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            ModuleLoader.cppm
    PRIVATE
        ModuleLoader-impl.cpp
        )
target_link_libraries(juno-pl-module-loader
    PUBLIC juno-pl-diagnostics juno-pl-parse-nodes juno-pl-source-provider
    PRIVATE juno-pl-common juno-pl-lexer juno-pl-parser juno-pl-semantic-analyzer)
target_compile_features(juno-pl-module-loader PUBLIC cxx_std_23)
