# Mods for OpenRAC's native port, one folder each (built as the mod SDK's template does).
#
#   python3 tools/fetch_sdk.py                     # the SDK sdk.lock pins, into .sdk/
#   cmake -S . -B build -G Ninja
#   cmake --build build
#   python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/*   # dist/<id>-<version>-<platform>.zip
#
# Push a tag <id>-v<version> and the workflow (.github/workflows/build.yml) publishes that mod's
# release, which the launcher installs from.
cmake_minimum_required(VERSION 3.20)
project(xvalette_mods LANGUAGES C CXX)

# The SDK: the release sdk.lock pins (tools/fetch_sdk.py puts it in .sdk/); OPENRAC_SDK=<dir> (an
# unpacked SDK, or sdk/ in a checkout of OpenRAC) or OpenRACMod_DIR=<dir>/cmake for another.
if(NOT OpenRACMod_DIR)
  if(DEFINED OPENRAC_SDK)
    set(OpenRACMod_DIR "${OPENRAC_SDK}/cmake")
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock" lock)
    string(JSON sdk_version GET "${lock}" version)
    set(OpenRACMod_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.sdk/openrac-mod-sdk-${sdk_version}/cmake")
    if(NOT EXISTS "${OpenRACMod_DIR}/OpenRACModConfig.cmake")
      message(FATAL_ERROR "No OpenRAC mod SDK ${sdk_version}: run python3 tools/fetch_sdk.py first "
                          "(or pass -DOPENRAC_SDK=<an unpacked SDK>)")
    endif()
  endif()
endif()
find_package(OpenRACMod 1.20 REQUIRED)

# Every mod openrac-mods.json lists.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/openrac-mods.json" index)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS openrac-mods.json)
string(JSON count LENGTH "${index}" mods)
math(EXPR last "${count} - 1")
foreach(i RANGE ${last})
  string(JSON folder GET "${index}" mods ${i})
  add_subdirectory(${folder})
endforeach()
