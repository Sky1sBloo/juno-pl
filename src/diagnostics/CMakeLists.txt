add_library(juno-pl-diagnostics)
target_sources(juno-pl-diagnostics
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            Diagnostics.cppm
            Diagnostic.cppm
            SourceFile.cppm
    PRIVATE
        Diagnostics-impl.cpp
        )
target_link_libraries(juno-pl-diagnostics PUBLIC juno-pl-common PRIVATE juno-pl-source-provider)
target_compile_features(juno-pl-diagnostics PUBLIC cxx_std_23)
