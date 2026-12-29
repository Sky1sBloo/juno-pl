add_library(juno-pl-metadata)
target_sources(
  juno-pl-metadata
  PUBLIC
  FILE_SET CXX_MODULES FILES Metadata.cppm
  PRIVATE Metadata.cpp)
target_compile_features(juno-pl-metadata PUBLIC cxx_std_23)

