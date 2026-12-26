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

# Tests of the library. They also use its platform layer, so that they run on
# every system.
foreach(name manager tail)
    add_executable(test_${name} dptest.h test_${name}.c)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/src/lib/src")
    target_compile_options(test_${name} PRIVATE ${PL_WARNINGS})
    target_link_libraries(test_${name} PRIVATE dpal)
    add_test(NAME test_${name} COMMAND test_${name})
endforeach()

if(WITH_CLI AND UNIX)
    add_test(NAME test_cli
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test_cli.sh" "$<TARGET_FILE:dpal-cli>")
    add_test(NAME test_smoke
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test_smoke.sh" "$<TARGET_FILE:dpal-cli>")
    # What 1.x did and is still relied upon.
    add_test(NAME test_compat
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test_compat.sh" "$<TARGET_FILE:dpal-cli>")
endif()
