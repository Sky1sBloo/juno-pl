add_library(juno-pl-source-provider)
target_sources(juno-pl-source-provider
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            SourceError.cppm
            SourceProvider.cppm
            FileSystemSource.cppm
    PRIVATE
        FileSystemSource.cpp
)
target_compile_features(juno-pl-source-provider PUBLIC cxx_std_23)
