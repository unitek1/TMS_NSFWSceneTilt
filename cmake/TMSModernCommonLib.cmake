# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 cashboxs (original material only)
# See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.
function(tms_add_commonlib)
    if(NOT EXISTS "${COMMONLIBSSE_SOURCE_DIR}/CMakeLists.txt" OR
       NOT EXISTS "${COMMONLIBSSE_SOURCE_DIR}/extern/openvr/headers/openvr.h")
        message(FATAL_ERROR "Set COMMONLIBSSE_SOURCE_DIR to matching CommonLibSSE-NG source with OpenVR initialized.")
    endif()
    foreach(runtime IN ITEMS SE AE VR)
        set(ENABLE_SKYRIM_${runtime} ON CACHE BOOL "" FORCE)
    endforeach()
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(COMMONLIB_PREBUILT OFF CACHE BOOL "" FORCE)
    set(COMMONLIB_PREBUILT_DIR "" CACHE PATH "" FORCE)
    add_subdirectory("${COMMONLIBSSE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/CommonLibSSE")
endfunction()
