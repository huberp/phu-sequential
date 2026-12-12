foreach(bundle IN ITEMS "${VST3_BUNDLE}" "${AU_BUNDLE}")
    set(plist "${bundle}/Contents/Info.plist")
    set(binary "${bundle}/Contents/MacOS/${PRODUCT}")
    if(NOT IS_DIRECTORY "${bundle}" OR NOT EXISTS "${plist}" OR NOT EXISTS "${binary}")
        message(FATAL_ERROR "Missing complete plugin bundle: ${bundle}")
    endif()
    execute_process(COMMAND "${PLISTBUDDY_EXECUTABLE}" -c "Print :CFBundleShortVersionString" "${plist}"
        OUTPUT_VARIABLE bundle_version OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_VARIABLE error RESULT_VARIABLE result)
    if(NOT result STREQUAL "0" OR NOT bundle_version STREQUAL EXPECTED_VERSION)
        message(FATAL_ERROR "Bundle version mismatch in ${bundle}: expected ${EXPECTED_VERSION}, got '${bundle_version}'. ${error}")
    endif()
    execute_process(COMMAND "${LIPO_EXECUTABLE}" -verify_arch "${EXPECTED_ARCH}" "${binary}"
        ERROR_VARIABLE error RESULT_VARIABLE result)
    if(NOT result STREQUAL "0")
        message(FATAL_ERROR "Bundle ${bundle} does not contain ${EXPECTED_ARCH}: ${error}")
    endif()
endforeach()
