cmake_minimum_required(VERSION 3.20)
project(ShortsGenerator LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ShortsGenerator WIN32
  src/main.cpp
  src/res.rc
)
target_include_directories(ShortsGenerator PRIVATE src)
target_compile_definitions(ShortsGenerator PRIVATE UNICODE _UNICODE)
if(MSVC)
  target_compile_options(ShortsGenerator PRIVATE /utf-8 /EHsc /O2 /W3 /bigobj)
endif()
target_link_libraries(ShortsGenerator PRIVATE gdiplus gdi32 user32 shell32 comdlg32 comctl32 ole32 advapi32)
