add_library(juno-pl-lsp-position)
target_sources(juno-pl-lsp-position
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            PositionConverter.cppm
    PRIVATE
        PositionConverter-impl.cpp
)
target_link_libraries(juno-pl-lsp-position PUBLIC juno-pl-diagnostics)
target_compile_features(juno-pl-lsp-position PUBLIC cxx_std_23)

add_executable(juno-pl-lsp)
target_sources(juno-pl-lsp
    PRIVATE
        FILE_SET CXX_MODULES
        FILES
            LspServer.cppm
            LspTransport.cppm
    PRIVATE
        Lsp.cpp
        LspServer-impl.cpp
        LspTransport-impl.cpp
)
target_link_libraries(juno-pl-lsp
    PRIVATE
        juno-pl-lsp-position
        juno-pl-lsp-completion
        juno-pl-lsp-symbols
        juno-pl-common
        juno-pl-lexer
        juno-pl-parser
        juno-pl-parse-nodes
        juno-pl-stl
        juno-pl-semantic-analyzer
        juno-pl-config
        juno-pl-diagnostics
        juno-pl-module-loader
        juno-pl-source-provider
        juno-pl-compiler
        juno-pl-metadata
        nlohmann_json
)
target_compile_features(juno-pl-lsp PRIVATE cxx_std_23)

add_library(juno-pl-lsp-completion)
target_sources(juno-pl-lsp-completion
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            Completion.cppm
    PRIVATE
        Completion-impl.cpp
)
target_link_libraries(juno-pl-lsp-completion
    PUBLIC
        juno-pl-semantic-analyzer
    PRIVATE
        juno-pl-common
        juno-pl-lexer
        juno-pl-stl
        juno-pl-metadata
        juno-pl-diagnostics
)
target_compile_features(juno-pl-lsp-completion PUBLIC cxx_std_23)

add_library(juno-pl-lsp-symbols)
target_sources(juno-pl-lsp-symbols
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            SymbolFeatures.cppm
            SignatureHelp.cppm
    PRIVATE
        SymbolFeatures-impl.cpp
        SignatureHelp-impl.cpp
        DocumentFeatures-impl.cpp
)
target_link_libraries(juno-pl-lsp-symbols
    PUBLIC
        juno-pl-semantic-analyzer
        juno-pl-diagnostics
        juno-pl-module-loader
    PRIVATE
        juno-pl-common
        juno-pl-lexer
        juno-pl-stl
        juno-pl-metadata
        juno-pl-lsp-position
)
target_compile_features(juno-pl-lsp-symbols PUBLIC cxx_std_23)

add_library(juno-pl-lsp-signature-help INTERFACE)
target_link_libraries(juno-pl-lsp-signature-help INTERFACE juno-pl-lsp-symbols)
