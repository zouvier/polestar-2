cmake_minimum_required(VERSION 3.20)
project(P2FacetedCompanion LANGUAGES CXX)

# Standalone project or optional add_subdirectory. Neither target needs p2core.
option(P2_FACETED_READBACK "Build the independent OCCT reader" ON)
add_executable(p2_faceted_step faceted_step.cpp)
target_compile_features(p2_faceted_step PRIVATE cxx_std_20)
set_target_properties(p2_faceted_step PROPERTIES CXX_EXTENSIONS OFF)

if(P2_FACETED_READBACK)
  if(NOT TARGET TKDESTEP)
    find_package(OpenCASCADE CONFIG REQUIRED)
  endif()
  add_executable(p2_check_step check_step.cpp)
  target_compile_features(p2_check_step PRIVATE cxx_std_20)
  set_target_properties(p2_check_step PROPERTIES CXX_EXTENSIONS OFF)
  target_include_directories(p2_check_step SYSTEM PRIVATE "${OpenCASCADE_INCLUDE_DIR}")
  target_link_libraries(p2_check_step PRIVATE TKDESTEP TKXSBase TKTopAlgo TKBRep
                        TKG3d TKG2d TKGeomBase TKMath TKernel)
endif()
