set(PHU_LINUX_ARCH "" CACHE STRING "Native Linux architecture: x64 or arm64")
if(PHU_LINUX_ARCH STREQUAL "x64" AND CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "x86_64")
    set(linux_binary_arch "x86_64")
    set(deb_arch "amd64")
elseif(PHU_LINUX_ARCH STREQUAL "arm64" AND CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set(linux_binary_arch "aarch64")
    set(deb_arch "arm64")
else()
    message(FATAL_ERROR "PHU_LINUX_ARCH must match the native Linux host architecture.")
endif()

if(NOT EXISTS "/etc/os-release")
    message(FATAL_ERROR "Cannot determine the Linux distribution: /etc/os-release is missing.")
endif()
file(STRINGS "/etc/os-release" os_id REGEX "^ID=")
file(STRINGS "/etc/os-release" os_version REGEX "^VERSION_ID=")
string(REGEX REPLACE "^ID=\"?([a-z0-9._-]+)\"?$" "\\1" os_id "${os_id}")
string(REGEX REPLACE "^VERSION_ID=\"?([a-zA-Z0-9._-]+)\"?$" "\\1" os_version "${os_version}")
if(NOT os_id MATCHES "^[a-z0-9._-]+$" OR NOT os_version MATCHES "^[a-zA-Z0-9._-]+$")
    message(FATAL_ERROR "Cannot determine the Linux distribution and version from /etc/os-release.")
endif()

if(os_id STREQUAL "debian" OR os_id STREQUAL "ubuntu")
    set(linux_generator DEB)
    set(linux_destination "usr/lib/vst3/PHU")
    find_program(PHU_DPKG_SHLIBDEPS NAMES dpkg-shlibdeps REQUIRED)
    find_program(PHU_DPKG NAMES dpkg REQUIRED)
elseif(os_id STREQUAL "fedora")
    set(linux_generator RPM)
    set(linux_destination "usr/lib64/vst3/PHU")
    find_program(PHU_RPMBUILD NAMES rpmbuild REQUIRED)
else()
    message(FATAL_ERROR "Unsupported Linux packaging distribution: ${os_id}. Use Debian, Ubuntu or Fedora.")
endif()

get_filename_component(cmake_bin "${CMAKE_COMMAND}" DIRECTORY)
find_program(PHU_CPACK_EXECUTABLE NAMES cpack HINTS "${cmake_bin}" REQUIRED)
find_program(PHU_READELF_EXECUTABLE NAMES readelf REQUIRED)
set(bundle "${PHU_PLUGIN_BUILD}/src/${PHU_PRODUCT}_artefacts/Release/VST3/${PHU_PRODUCT}.vst3")
set(check_command
    "${CMAKE_COMMAND}"
    "-DBUNDLE=${bundle}"
    "-DPRODUCT=${PHU_PRODUCT}"
    "-DEXPECTED_VERSION=${major}.${minor}.${patch}"
    "-DEXPECTED_ARCH=${linux_binary_arch}"
    "-DREADELF_EXECUTABLE=${PHU_READELF_EXECUTABLE}"
    -P "${CMAKE_CURRENT_LIST_DIR}/VerifyInputs.cmake")
execute_process(COMMAND ${check_command} COMMAND_ERROR_IS_FATAL ANY)

set(linux_version "${major}.${minor}.${patch}")
if(NOT rc STREQUAL "")
    string(APPEND linux_version "~rc${rc}")
endif()
set(linux_baseline "${os_id}${os_version}")

install(DIRECTORY "${bundle}" DESTINATION "${linux_destination}"
    USE_SOURCE_PERMISSIONS COMPONENT native)
install(DIRECTORY "${bundle}" DESTINATION "."
    USE_SOURCE_PERMISSIONS COMPONENT portable)
configure_file("${CMAKE_CURRENT_LIST_DIR}/INSTALL.txt.in"
    "${CMAKE_CURRENT_BINARY_DIR}/INSTALL.txt" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/INSTALL.txt" DESTINATION "." COMPONENT portable)

string(REPLACE "'" "'\"'\"'" PHU_DONATION_URL_SHELL "${PHU_DONATION_URL}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/postinst.in" "${CMAKE_CURRENT_BINARY_DIR}/postinst"
    @ONLY FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
configure_file("${CMAKE_CURRENT_LIST_DIR}/post.in" "${CMAKE_CURRENT_BINARY_DIR}/post"
    @ONLY FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

set(CPACK_PACKAGE_NAME "${PHU_PRODUCT}")
set(CPACK_PACKAGE_VENDOR "${PHU_PUBLISHER}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PHU_PRODUCT} VST3 MIDI sequencer")
set(CPACK_PACKAGE_VERSION "${linux_version}")
set(CPACK_PACKAGE_FILE_NAME "${PHU_PRODUCT}-${PHU_RELEASE_TAG}-linux-${PHU_LINUX_ARCH}-${linux_baseline}")
set(CPACK_PACKAGING_INSTALL_PREFIX "/")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_PHU_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/CPackProjectConfig.cmake")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${PHU_PUBLISHER}")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "${deb_arch}")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "${PHU_LINUX_DEB_DYNAMIC_DEPENDS}")
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_CURRENT_BINARY_DIR}/postinst")
set(CPACK_RPM_PACKAGE_ARCHITECTURE "${linux_binary_arch}")
set(CPACK_RPM_PACKAGE_AUTOREQ ON)
set(CPACK_RPM_PACKAGE_AUTOPROV OFF)
string(JOIN ", " CPACK_RPM_PACKAGE_REQUIRES ${PHU_LINUX_RPM_DYNAMIC_DEPENDS})
set(CPACK_RPM_POST_INSTALL_SCRIPT_FILE "${CMAKE_CURRENT_BINARY_DIR}/post")
include(CPack)

add_custom_target(installer
    COMMAND ${check_command}
    COMMAND "${PHU_CPACK_EXECUTABLE}" --config "${CMAKE_CURRENT_BINARY_DIR}/CPackConfig.cmake"
        -G "${linux_generator}" -B "${CMAKE_CURRENT_BINARY_DIR}"
    COMMAND "${PHU_CPACK_EXECUTABLE}" --config "${CMAKE_CURRENT_BINARY_DIR}/CPackConfig.cmake"
        -G ZIP -B "${CMAKE_CURRENT_BINARY_DIR}"
    VERBATIM)
