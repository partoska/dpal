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

# The dpal command line tool, built on the public functions of libdpal only.

if(WIN32)
    set(DPAL_CLI_PLAT_SRCS src/plat_win32.c)
else()
    set(DPAL_CLI_PLAT_SRCS src/plat_posix.c)
endif()

add_executable(dpal-cli
    src/main.c src/arg.h src/arg.c src/help.h src/help.c
    src/ctrl.h src/ctrl.c src/cmd.h src/cmd.c src/log.h src/log.c
    src/out.h src/out.c src/plat.h src/plat.c ${DPAL_CLI_PLAT_SRCS})
set_target_properties(dpal-cli PROPERTIES OUTPUT_NAME dpal)
target_compile_options(dpal-cli PRIVATE ${PL_WARNINGS} ${PL_SANITIZERS_STRICT})
target_link_libraries(dpal-cli PRIVATE dpal)

if(WIN32)
    set(DPAL_ICON "${PROJECT_SOURCE_DIR}/assets/installer/dpal.ico")
    configure_file(src/dpal.rc.in "${CMAKE_CURRENT_BINARY_DIR}/dpal.rc" @ONLY)
    target_sources(dpal-cli PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/dpal.rc")
endif()

install(TARGETS dpal-cli RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
