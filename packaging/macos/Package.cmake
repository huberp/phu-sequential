set(PHU_MACOS_ARCH "" CACHE STRING "Native macOS architecture: x64 or arm64")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env LC_ALL=C /usr/sbin/sysctl -n hw.optional.arm64
    OUTPUT_VARIABLE host_arm64 OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE host_probe ERROR_VARIABLE host_error)
if(NOT host_probe STREQUAL "0" AND host_error MATCHES "unknown oid 'hw.optional.arm64'")
    set(host_arm64 "0")
elseif(NOT host_probe STREQUAL "0")
    message(FATAL_ERROR "Cannot determine native macOS architecture: ${host_error}")
endif()
if(PHU_MACOS_ARCH STREQUAL "x64" AND CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "x86_64"
   AND (host_arm64 STREQUAL "" OR host_arm64 STREQUAL "0"))
    set(macos_binary_arch "x86_64")
elseif(PHU_MACOS_ARCH STREQUAL "arm64" AND CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "arm64"
       AND host_arm64 STREQUAL "1")
    set(macos_binary_arch "arm64")
else()
    message(FATAL_ERROR "PHU_MACOS_ARCH must match the native macOS host architecture.")
endif()

find_program(PHU_LIPO_EXECUTABLE NAMES lipo REQUIRED)
find_program(PHU_PLISTBUDDY_EXECUTABLE NAMES PlistBuddy HINTS /usr/libexec REQUIRED)
get_filename_component(cmake_bin "${CMAKE_COMMAND}" DIRECTORY)
find_program(PHU_CPACK_EXECUTABLE NAMES cpack HINTS "${cmake_bin}" REQUIRED)

set(artefacts "${PHU_PLUGIN_BUILD}/src/${PHU_PRODUCT}_artefacts/Release")
set(vst3_bundle "${artefacts}/VST3/${PHU_PRODUCT}.vst3")
set(au_bundle "${artefacts}/AU/${PHU_PRODUCT}.component")
set(check_command
    "${CMAKE_COMMAND}"
    "-DVST3_BUNDLE=${vst3_bundle}"
    "-DAU_BUNDLE=${au_bundle}"
    "-DPRODUCT=${PHU_PRODUCT}"
    "-DEXPECTED_VERSION=${major}.${minor}.${patch}"
    "-DEXPECTED_ARCH=${macos_binary_arch}"
    "-DLIPO_EXECUTABLE=${PHU_LIPO_EXECUTABLE}"
    "-DPLISTBUDDY_EXECUTABLE=${PHU_PLISTBUDDY_EXECUTABLE}"
    -P "${CMAKE_CURRENT_LIST_DIR}/VerifyInputs.cmake")
execute_process(COMMAND ${check_command} COMMAND_ERROR_IS_FATAL ANY)

install(DIRECTORY "${vst3_bundle}" DESTINATION "Library/Audio/Plug-Ins/VST3/PHU"
    USE_SOURCE_PERMISSIONS COMPONENT plugins)
install(DIRECTORY "${au_bundle}" DESTINATION "Library/Audio/Plug-Ins/Components"
    USE_SOURCE_PERMISSIONS COMPONENT plugins)

math(EXPR receipt_patch "${patch} * 1000 + ${ordinal}")
set(CPACK_GENERATOR "productbuild")
set(CPACK_PACKAGE_NAME "${PHU_PRODUCT}")
set(CPACK_PACKAGE_VENDOR "${PHU_PUBLISHER}")
set(CPACK_PACKAGE_VERSION "${major}.${minor}.${receipt_patch}")
set(CPACK_PHU_RELEASE_TAG "${PHU_RELEASE_TAG}")
set(CPACK_PACKAGE_FILE_NAME "${PHU_PRODUCT}-${PHU_RELEASE_TAG}-macos-${PHU_MACOS_ARCH}")
set(CPACK_PACKAGING_INSTALL_PREFIX "/")
set(CPACK_PRODUCTBUILD_IDENTIFIER "${PHU_MACOS_PACKAGE_ID}")
set(CPACK_PRODUCTBUILD_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL plugins)
set(CPACK_PRODUCTBUILD_DOMAINS ON)
set(CPACK_PRODUCTBUILD_DOMAINS_ANYWHERE OFF)
set(CPACK_PRODUCTBUILD_DOMAINS_USER OFF)
set(CPACK_PRODUCTBUILD_DOMAINS_ROOT ON)
set(CPACK_PRODUCTBUILD_RESOURCES_DIR "${CMAKE_CURRENT_BINARY_DIR}/resources")
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/CPackProjectConfig.cmake")

file(MAKE_DIRECTORY "${CPACK_PRODUCTBUILD_RESOURCES_DIR}")
string(REPLACE "&" "&amp;" PHU_DONATION_URL_HTML "${PHU_DONATION_URL}")
string(REPLACE "<" "&lt;" PHU_DONATION_URL_HTML "${PHU_DONATION_URL_HTML}")
string(REPLACE ">" "&gt;" PHU_DONATION_URL_HTML "${PHU_DONATION_URL_HTML}")
string(REPLACE "\"" "&quot;" PHU_DONATION_URL_HTML "${PHU_DONATION_URL_HTML}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/Conclusion.html.in"
    "${CPACK_PRODUCTBUILD_RESOURCES_DIR}/Conclusion.html" @ONLY)
configure_file("${CMAKE_CURRENT_LIST_DIR}/Components.plist.in"
    "${CMAKE_CURRENT_BINARY_DIR}/Components.plist" @ONLY)

include(CPack)
cpack_add_component(plugins REQUIRED
    DISPLAY_NAME "${PHU_PRODUCT} VST3 and AU"
    PLIST "${CMAKE_CURRENT_BINARY_DIR}/Components.plist")

add_custom_target(installer
    COMMAND ${check_command}
    COMMAND "${PHU_CPACK_EXECUTABLE}" --config "${CMAKE_CURRENT_BINARY_DIR}/CPackConfig.cmake"
        -C Release -B "${CMAKE_CURRENT_BINARY_DIR}"
    VERBATIM)
