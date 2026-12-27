cmake_minimum_required(VERSION 3.24)
project(P2Reference VERSION 2.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(P2_STEP "Build the native Open CASCADE STEP writer and round-trip checker" ON)
include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(MANIFOLD_TEST OFF CACHE BOOL "" FORCE)
set(MANIFOLD_CBIND OFF CACHE BOOL "" FORCE)
set(MANIFOLD_PAR OFF CACHE BOOL "" FORCE)
set(MANIFOLD_DOWNLOADS OFF CACHE BOOL "" FORCE)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_Declare(manifold
  URL https://codeload.github.com/elalish/manifold/tar.gz/refs/tags/v4.0.0
  URL_HASH SHA256=9de660d74004d2fd0ee13f5c05638069130e3ca9afc4ef75d2089283788ab13e
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(jsoncpp_header
  URL https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.12.0
  URL_HASH SHA256=4b92eb0c06d10683f7447ce9406cb97cd4b453be18d7279320f7b2f025c10187
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(manifold jsoncpp_header)
find_package(ZLIB REQUIRED)
add_library(p2core STATIC
  src/config.cpp src/geometry.cpp src/surface.cpp src/body.cpp src/exterior.cpp src/bonnet_form.cpp src/bonnet_catch.cpp src/dash_ducts.cpp src/selector.cpp src/disconnect.cpp src/divider.cpp src/excursion.cpp src/coupon.cpp src/reach.cpp src/gate_hardware.cpp src/hood_hardware.cpp src/pack_modules.cpp src/appearance.cpp src/rear_retention.cpp src/display.cpp src/roof_return.cpp
  src/fascia_retention.cpp src/screen_drive.cpp src/parking.cpp src/mirror_mount.cpp
  src/aperture.cpp src/tires.cpp src/inflation.cpp src/restraints.cpp src/markings.cpp
  src/weatherstrip.cpp src/window_lift.cpp src/sash_hardware.cpp src/seat_trim.cpp src/console.cpp
  src/seat_tracks.cpp src/knuckles.cpp src/door_check.cpp src/pillar_joints.cpp src/front_axle.cpp
  src/uprights.cpp src/sills.cpp src/rear_axle.cpp src/scuttle_modules.cpp src/scuttle.cpp
  src/front_carrier.cpp src/drives.cpp src/drive_pump.cpp src/impact.cpp src/struts.cpp src/aprons.cpp src/shocks.cpp
  src/bulkhead.cpp src/quarter_steel.cpp src/wheelhouses.cpp src/rear_wall.cpp src/rear_floor.cpp
  src/grille_mounts.cpp src/smartzone.cpp src/bench.cpp src/rear_posts.cpp src/entry.cpp
  src/floor.cpp src/arch_trim.cpp src/door_blades.cpp src/rockers.cpp src/profile.cpp
  src/headlining.cpp src/mirrors.cpp src/pulls.cpp src/cooling.cpp src/expansion_tank.cpp src/front_floor.cpp
  src/deflectors.cpp src/shields.cpp src/openings.cpp src/interfaces.cpp src/hinges.cpp
  src/linkages.cpp src/brakes.cpp src/rolling.cpp src/chassis.cpp src/pack.cpp src/linearize.cpp
  src/wheel_study.cpp src/catalogue.cpp src/end_frames.cpp src/tail_catch.cpp src/wheel.cpp src/cargo.cpp
  src/seating.cpp src/compartments.cpp src/assembly.cpp src/inserts.cpp src/optics.cpp src/lamp_retention.cpp
  src/underbody.cpp src/fascias.cpp src/panels.cpp src/closures.cpp src/structure.cpp
  src/door_trim.cpp src/glazing.cpp src/cladding.cpp src/print.cpp src/running_gear.cpp
  src/interior.cpp src/export.cpp src/measure.cpp src/survey.cpp src/scan_patch.cpp src/gauge.cpp
  src/drawings.cpp src/contact.cpp src/clearance.cpp src/steering_column.cpp src/door_latch.cpp
  src/pack_pumps.cpp
)
target_include_directories(p2core PUBLIC include)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/part-numbers.json)
file(READ config/part-numbers.json P2_REFERENCES)
# A single raw literal would exceed the standard C++ string length limit.
# Keep each JSON line in its own array element, including the final empty line.
string(REPLACE "\n" ")catalogue\",\n        R\"catalogue(" P2_REFERENCES "${P2_REFERENCES}")
configure_file(src/part-numbers.hpp.in part-numbers.hpp @ONLY)
set_source_files_properties(src/catalogue.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(p2core PUBLIC manifold nlohmann_json::nlohmann_json ZLIB::ZLIB)
if(P2_STEP)
  list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.deps/cad")
  find_package(OpenCASCADE CONFIG REQUIRED)
  target_include_directories(p2core SYSTEM PRIVATE "${OpenCASCADE_INCLUDE_DIR}")
  target_link_libraries(p2core PRIVATE TKDESTEP TKXCAF TKCAF TKLCAF TKTopAlgo TKPrim TKBool TKBO TKOffset TKShHealing)
  target_sources(p2core PRIVATE src/cad.cpp)
  target_compile_definitions(p2core PUBLIC P2_HAS_STEP)
  function(p2_qa name)
    add_executable(p2_${name} tools/${name}.cpp)
    target_include_directories(p2_${name} SYSTEM PRIVATE "${OpenCASCADE_INCLUDE_DIR}")
    target_link_libraries(p2_${name} PRIVATE p2core TKDESTEP TKXCAF TKCAF TKLCAF TKTopAlgo TKBool TKBO TKShHealing)
  endfunction()
  p2_qa(native)
  p2_qa(products)
  p2_qa(kit_check)
  find_package(Threads REQUIRED)
  p2_qa(neighbours)
  p2_qa(interference)
  target_link_libraries(p2_interference PRIVATE Threads::Threads)
  target_link_libraries(p2_neighbours PRIVATE Threads::Threads)
endif()
if(MSVC)
  target_compile_options(p2core PRIVATE /W4 /permissive-)
else()
  target_compile_options(p2core PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_executable(p2_collect tools/collect.cpp)
target_link_libraries(p2_collect PRIVATE nlohmann_json::nlohmann_json)
add_executable(p2 src/main.cpp)
target_link_libraries(p2 PRIVATE p2core)
enable_testing()
option(P2_FACETED "Build the separate triangle-preserving STEP writer" ON)
if(P2_FACETED)
  set(P2_FACETED_READBACK ${P2_STEP})
  add_subdirectory(tools/faceted)
  find_package(Python3 3.10 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME faceted_contract COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/faceted/tests/test_companion.py" "$<TARGET_FILE_DIR:p2_faceted_step>")
    if(P2_STEP)
      add_test(NAME assembly_contract COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/assembly_contract.py"
        "$<TARGET_FILE:p2_faceted_step>" "$<TARGET_FILE:p2_collect>" "$<TARGET_FILE:p2_kit_check>")
    endif()
  endif()
endif()
if(P2_STEP)
  add_executable(p2_interference_tests tests/interference.cpp)
  target_include_directories(p2_interference_tests SYSTEM PRIVATE "${OpenCASCADE_INCLUDE_DIR}")
  target_link_libraries(p2_interference_tests PRIVATE p2core TKTopAlgo TKPrim TKBool TKBO)
  add_test(NAME interference_contract COMMAND p2_interference_tests)
endif()
add_executable(p2_tests tests/tests.cpp)
target_link_libraries(p2_tests PRIVATE p2core)
add_test(NAME reference_contract COMMAND p2_tests "${CMAKE_SOURCE_DIR}/config")
add_executable(p2_door_sweep tools/door_sweep.cpp)
target_link_libraries(p2_door_sweep PRIVATE p2core)
add_test(NAME paired_door_sweep COMMAND p2_door_sweep --test)
add_executable(p2_contact_tests tests/contact.cpp)
target_link_libraries(p2_contact_tests PRIVATE p2core)
add_test(NAME contact_contract COMMAND p2_contact_tests)
add_executable(p2_sheets tools/sheets.cpp)
target_link_libraries(p2_sheets PRIVATE p2core)
add_test(NAME sheet_contract COMMAND p2_sheets 3)
add_executable(p2_clearance_tests tests/clearance.cpp)
target_link_libraries(p2_clearance_tests PRIVATE p2core)
add_test(NAME clearance_contract COMMAND p2_clearance_tests)
add_executable(p2_print_archive tests/print_archive.cpp)
target_link_libraries(p2_print_archive PRIVATE p2core)
add_test(NAME print_archive_contract COMMAND p2_print_archive)

# Independent checks on reconstructed attachment interfaces.
foreach(fixture IN ITEMS tray_seats tray_sides lamp_seats fan_seats tray_edge pull_seats door_loom
    drive_shelf
    antenna_seat liftback_gutter gate_foot screen_return sash_return rear_strap plate_light
    blade_roots tray_draws screen_post paint_return hood_roll liner_flap
    door_wall rear_cushion lift_stop pickup_guide display_posts socket_seats release_light display_path steering_tip
    heel_pocket heel_web heel_interchange rear_parking_transition
    expansion_tank pack_pumps drive_pump charge_slide drive_outputs rear_roll rear_receiver cargo_support extension_keeper)
  add_executable(p2_${fixture} tests/${fixture}.cpp)
  target_link_libraries(p2_${fixture} PRIVATE p2core)
  add_test(NAME ${fixture}_contract COMMAND p2_${fixture})
endforeach()
target_include_directories(p2_gate_foot PRIVATE src)
target_include_directories(p2_rear_strap PRIVATE src)

# This comparison needs a vehicle GLB from before the pickups were added,
# config/wheels.json and an empty output directory, in that order.
add_executable(p2_wheel_speed tests/wheel_speed.cpp)
target_link_libraries(p2_wheel_speed PRIVATE p2core)

# The wheel display regression uses an existing all-wheels generation.
add_executable(p2_wheel_motion tests/wheel_motion.cpp)
target_link_libraries(p2_wheel_motion PRIVATE p2core)
set(P2_WHEEL_MOTION_MODEL "" CACHE PATH "Generated vehicle and wheel layers for the display test")
if(P2_WHEEL_MOTION_MODEL)
  foreach(asset IN ITEMS vehicle.glb layers/factory20.glb layers/square20.glb
      layers/study19.glb layers/study21.glb)
    if(NOT EXISTS "${P2_WHEEL_MOTION_MODEL}/${asset}")
      message(FATAL_ERROR "Wheel display test requires ${P2_WHEEL_MOTION_MODEL}/${asset}")
    endif()
  endforeach()
  add_test(NAME wheel_motion_contract COMMAND p2_wheel_motion
    "${P2_WHEEL_MOTION_MODEL}" "${CMAKE_CURRENT_SOURCE_DIR}/config/wheels.json")
endif()

# The pickup display test reads a generated vehicle with staged sensor paths.
add_executable(p2_pickup_motion tests/pickup_motion.cpp)
target_link_libraries(p2_pickup_motion PRIVATE p2core)
set(P2_PICKUP_MOTION_GLB "" CACHE FILEPATH "Generated vehicle GLB with staged wheel speed sensors")
if(P2_PICKUP_MOTION_GLB)
  if(NOT EXISTS "${P2_PICKUP_MOTION_GLB}" OR IS_DIRECTORY "${P2_PICKUP_MOTION_GLB}")
    message(FATAL_ERROR "Pickup display test requires a vehicle GLB at ${P2_PICKUP_MOTION_GLB}")
  endif()
  add_test(NAME pickup_motion_contract COMMAND p2_pickup_motion "${P2_PICKUP_MOTION_GLB}")
endif()
