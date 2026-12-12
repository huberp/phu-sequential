file(READ "${BUILD_DIR}/runtime-version.txt" runtime_version)
string(STRIP "${runtime_version}" runtime_version)
execute_process(COMMAND "${ISCC_EXECUTABLE}"
    "/DProduct=${PRODUCT}"
    "/DPublisher=${PUBLISHER}"
    "/DAppId=${APP_ID}"
    "/DTag=${TAG}"
    "/DDisplayVersion=${DISPLAY_VERSION}"
    "/DNumericVersion=${NUMERIC_VERSION}"
    "/DRuntimeVersion=${runtime_version}"
    "/DBinary=${BUNDLE}/Contents/x86_64-win/${PRODUCT}.vst3"
    "/DRedist=${REDIST}"
    "/DProductImage=${PRODUCT_IMAGE}"
    "/DDonationUrl=${DONATION_URL}"
    "/O${BUILD_DIR}"
    "/F${OUTPUT_NAME}"
    "${SOURCE_DIR}/windows/Installer.iss"
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Inno Setup build failed (${result}).")
endif()
if(NOT EXISTS "${BUILD_DIR}/${OUTPUT_NAME}.exe")
    message(FATAL_ERROR "Inno Setup did not produce ${OUTPUT_NAME}.exe.")
endif()
message(STATUS "Installer: ${BUILD_DIR}/${OUTPUT_NAME}.exe")
