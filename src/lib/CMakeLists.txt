# Daemon Pal - Compact user-space tool/library for process management.
# Copyright (C) 2024 Fabrika Charvat s.r.o. All rights reserved.
# Developed by Partoska Laboratory team, <https://lab.partoska.com>
#
# MIT License
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
#
# You can contact the author(s) via email at ask <at> partoska.com.
#

# libdpal: static by default, shared with -DBUILD_SHARED_LIBS=ON.

# The platform layer has one implementation per kind of system.
if(WIN32)
    set(DPAL_PLAT_SRCS
        src/plat/win32/win32.h src/plat/win32/win32.c src/plat/win32/system.c
        src/plat/win32/loop.c src/plat/win32/child.c src/plat/win32/link.c
        src/plat/win32/command.h src/plat/win32/command.c)
else()
    set(DPAL_PLAT_SRCS
        src/plat/posix/posix.h src/plat/posix/posix.c src/plat/posix/system.c
        src/plat/posix/loop.c src/plat/posix/child.c src/plat/posix/link.c)
endif()

add_library(dpal

    # Public headers
    inc/dptypes.h inc/dpal.h

    # Application layer
    src/app/manager.h src/app/manager.c src/app/server.c src/app/client.c
    src/app/reload.c src/app/tail.c src/app/status.c

    # Business layer
    src/bus/job.h src/bus/job.c src/bus/registry.h src/bus/registry.c
    src/bus/wire.h src/bus/wire.c

    # Core layer
    src/core/buffer.h src/core/buffer.c src/core/error.h src/core/error.c
    src/core/ini.h src/core/ini.c src/core/logfile.h src/core/logfile.c
    src/core/spec.h src/core/spec.c src/core/workdir.h src/core/workdir.c

    # Platform layer
    src/plat/child.h src/plat/link.h src/plat/loop.h src/plat/system.h
    src/plat/common.h src/plat/common.c ${DPAL_PLAT_SRCS})

target_include_directories(dpal PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/inc>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_include_directories(dpal PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(dpal PRIVATE ${PL_WARNINGS} ${PL_SANITIZERS_STRICT})
set_target_properties(dpal PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    PUBLIC_HEADER "inc/dptypes.h;inc/dpal.h"
    # A DLL exports nothing unless told; the API is functions only, so
    # exporting every symbol needs no dllexport in the headers.
    WINDOWS_EXPORT_ALL_SYMBOLS ON)

# On MSVC dpal.lib and dpal.pdb would clash with the dpal.exe of the
# command line tool in the shared output directory.
set(PL_LIB_NAME dpal)
if(MSVC)
    set(PL_LIB_NAME libdpal)
endif()
set_target_properties(dpal PROPERTIES OUTPUT_NAME ${PL_LIB_NAME})

# The prefix in dpal.pc is relative to the installed file, so it stays right
# under cmake --install --prefix and in unpacked archives.
# The base only has to be absolute (/ is not on Windows).
file(RELATIVE_PATH PL_PC_PREFIX
    "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}/pkgconfig" "${CMAKE_BINARY_DIR}")
string(REGEX REPLACE "/$" "" PL_PC_PREFIX "${PL_PC_PREFIX}")
configure_file(dpal.pc.in "${CMAKE_CURRENT_BINARY_DIR}/dpal.pc" @ONLY)

install(TARGETS dpal
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    PUBLIC_HEADER DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/dpal.pc"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
