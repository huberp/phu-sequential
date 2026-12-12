cmake_minimum_required(VERSION 3.31.6)
project(phu-installer LANGUAGES NONE)

include("${CMAKE_CURRENT_SOURCE_DIR}/Product.cmake")

set(PHU_PLUGIN_BUILD "" CACHE PATH "Configured application build directory")
set(PHU_RELEASE_TAG "" CACHE STRING "Release version, e.g. v1.0.0 or v1.0.0-rc1")
set(PHU_REDIST "" CACHE FILEPATH "Verified Microsoft VC++ x64 redistributable")
set(PHU_PRODUCT_IMAGE "${PHU_DEFAULT_PRODUCT_IMAGE}" CACHE FILEPATH "Product image for the installer")

file(STRINGS "${PHU_DONATION_SOURCE}" donation_line REGEX "string_view url = \"")
if(NOT donation_line MATCHES "url = \"(https://[^\"]+)\"")
    message(FATAL_ERROR "DonationUrl not found in ${PHU_DONATION_SOURCE}.")
endif()
set(PHU_DONATION_URL "${CMAKE_MATCH_1}")

if(NOT PHU_RELEASE_TAG MATCHES "^v(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)(-rc(0|[1-9][0-9]*))?$")
    message(FATAL_ERROR "PHU_RELEASE_TAG must be vM.m.p or vM.m.p-rcN.")
endif()
set(major "${CMAKE_MATCH_1}")
set(minor "${CMAKE_MATCH_2}")
set(patch "${CMAKE_MATCH_3}")
set(rc "${CMAKE_MATCH_5}")
if(major GREATER 255 OR minor GREATER 255 OR patch GREATER 64)
    message(FATAL_ERROR "Release version exceeds the supported version mapping limits.")
endif()
if(rc STREQUAL "")
    set(ordinal 999)
elseif(rc LESS 1 OR rc GREATER 998)
    message(FATAL_ERROR "Release candidate number must be between 1 and 998.")
else()
    set(ordinal "${rc}")
endif()
set(numeric_version "${major}.${minor}.${patch}.${ordinal}")
string(SUBSTRING "${PHU_RELEASE_TAG}" 1 -1 display_version)

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    include("${CMAKE_CURRENT_SOURCE_DIR}/macos/Package.cmake")
    return()
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    include("${CMAKE_CURRENT_SOURCE_DIR}/linux/Package.cmake")
    return()
endif()

if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows" OR
   NOT CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64)$" OR
   NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
    message(FATAL_ERROR "Only native Linux, macOS and Windows x64 installers are implemented.")
endif()

find_program(ISCC_EXECUTABLE NAMES ISCC.exe
    HINTS "$ENV{ProgramFiles\(x86\)}/Inno Setup 6" "$ENV{ProgramFiles}/Inno Setup 6"
    REQUIRED)
find_program(POWERSHELL_EXECUTABLE NAMES powershell.exe REQUIRED)
if(NOT EXISTS "${PHU_PRODUCT_IMAGE}" OR IS_DIRECTORY "${PHU_PRODUCT_IMAGE}")
    message(FATAL_ERROR "Product image not found: ${PHU_PRODUCT_IMAGE}")
endif()

set(bundle "${PHU_PLUGIN_BUILD}/src/${PHU_PRODUCT}_artefacts/Release/VST3/${PHU_PRODUCT}.vst3")
set(output_name "${PHU_PRODUCT}-${PHU_RELEASE_TAG}-windows-x64")

add_custom_target(installer ALL
    COMMAND "${POWERSHELL_EXECUTABLE}" -NoProfile -ExecutionPolicy Bypass
        -File "${CMAKE_CURRENT_SOURCE_DIR}/windows/VerifyInputs.ps1"
        -BuildDirectory "${PHU_PLUGIN_BUILD}" -Bundle "${bundle}"
        -Redist "${PHU_REDIST}" -Product "${PHU_PRODUCT}"
        -PluginVersion "${major}.${minor}.${patch}"
        -OutputFile "${CMAKE_CURRENT_BINARY_DIR}/runtime-version.txt"
    COMMAND "${CMAKE_COMMAND}"
        "-DISCC_EXECUTABLE=${ISCC_EXECUTABLE}"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DBUNDLE=${bundle}"
        "-DREDIST=${PHU_REDIST}"
        "-DPRODUCT=${PHU_PRODUCT}"
        "-DPUBLISHER=${PHU_PUBLISHER}"
        "-DAPP_ID=${PHU_APP_ID}"
        "-DTAG=${PHU_RELEASE_TAG}"
        "-DDISPLAY_VERSION=${display_version}"
        "-DNUMERIC_VERSION=${numeric_version}"
        "-DDONATION_URL=${PHU_DONATION_URL}"
        "-DPRODUCT_IMAGE=${PHU_PRODUCT_IMAGE}"
        "-DOUTPUT_NAME=${output_name}"
        "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/windows/Package.cmake"
    VERBATIM)
