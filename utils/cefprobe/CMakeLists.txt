# Probe of the CEF main menu (plans/main_menu_modernization.md), not part of the
# game build. Needs a CEF binary package:
#   cmake -S utils/cefprobe -B build/cefprobe -G Ninja -DCEF_ROOT=<package> -DCMAKE_BUILD_TYPE=Release
cmake_minimum_required(VERSION 3.21)
project(cefprobe C CXX)

set(CEF_ROOT "" CACHE PATH "unpacked CEF binary package")
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")
add_executable(cefprobe cefprobe.cpp)
SET_EXECUTABLE_TARGET_PROPERTIES(cefprobe)
add_dependencies(cefprobe libcef_dll_wrapper)
target_link_libraries(cefprobe libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
set_target_properties(cefprobe PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH TRUE)
COPY_FILES(cefprobe "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "$<TARGET_FILE_DIR:cefprobe>")
COPY_FILES(cefprobe "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "$<TARGET_FILE_DIR:cefprobe>")
