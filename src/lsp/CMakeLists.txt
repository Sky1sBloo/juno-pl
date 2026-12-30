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
