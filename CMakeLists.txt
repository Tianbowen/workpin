cmake_minimum_required(VERSION 3.24)
project(workpin VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(workpin WIN32
  src/main.cpp
  app.manifest
)

target_compile_definitions(workpin PRIVATE
  UNICODE
  _UNICODE
  _WIN32_WINNT=0x0A00
)

if(MSVC)
  set_property(TARGET workpin PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
  target_compile_options(workpin PRIVATE
    /W4
    /utf-8
    /EHsc
    /permissive-
    $<$<CONFIG:Release>:/O1 /GF /Gy /Gw /GR->
  )
  target_link_options(workpin PRIVATE
    $<$<CONFIG:Release>:/OPT:REF /OPT:ICF /INCREMENTAL:NO /DEBUG:NONE>
  )
else()
  target_compile_options(workpin PRIVATE -Os -ffunction-sections -fdata-sections -fno-rtti)
  target_link_options(workpin PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--gc-sections -mwindows)
endif()

target_link_libraries(workpin PRIVATE user32 gdi32 comctl32 comdlg32 shell32 ole32 uxtheme advapi32 version)
