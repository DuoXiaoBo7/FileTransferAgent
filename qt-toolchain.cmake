# Explicitly select the compiler and make tool provided by the local Qt installation.
# No Qt headers, libraries, or CMake packages are used by the project itself.
set(QT_ROOT "D:/Qt" CACHE PATH "Qt installation root")
set(QT_TOOLCHAIN_ROOT "${QT_ROOT}/Tools/mingw1310_64")

set(CMAKE_C_COMPILER "${QT_TOOLCHAIN_ROOT}/bin/gcc.exe")
set(CMAKE_CXX_COMPILER "${QT_TOOLCHAIN_ROOT}/bin/g++.exe")
set(CMAKE_RC_COMPILER "${QT_TOOLCHAIN_ROOT}/bin/windres.exe")
set(CMAKE_MAKE_PROGRAM "${QT_TOOLCHAIN_ROOT}/bin/mingw32-make.exe" CACHE FILEPATH "Qt MinGW make")
