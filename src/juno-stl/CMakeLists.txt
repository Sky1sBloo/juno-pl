add_library(juno-pl-stl)
target_sources(
  juno-pl-stl
  PUBLIC
  FILE_SET CXX_MODULES FILES StandardLibrary.cppm
  PRIVATE StandardLibrary.cpp
  FunctionRegistry.cpp)
target_compile_features(juno-pl-stl PUBLIC cxx_std_23)

