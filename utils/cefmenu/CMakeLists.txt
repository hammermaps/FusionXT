# Draws the HTML main menu, see cefmenu.cpp. Built by scripts/build_cefmenu.sh,
# not part of the game build: it needs a CEF binary package.
cmake_minimum_required(VERSION 3.21)
project(cefmenu C CXX)

set(CEF_ROOT "" CACHE PATH "unpacked CEF binary package")
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")
add_executable(cefmenu cefmenu.cpp)
SET_EXECUTABLE_TARGET_PROPERTIES(cefmenu)
add_dependencies(cefmenu libcef_dll_wrapper)
target_include_directories(cefmenu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../xash3d/3rdparty/mainui/html)
target_link_libraries(cefmenu libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
set_target_properties(cefmenu PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH TRUE
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
COPY_FILES(cefmenu "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "$<TARGET_FILE_DIR:cefmenu>")
COPY_FILES(cefmenu "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "$<TARGET_FILE_DIR:cefmenu>")
