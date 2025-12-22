cmake_minimum_required(VERSION 3.10)

project(HCMUS-WebSocketLANControl)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)
include_directories(lib/boost_1_89_0)

file(GLOB_RECURSE SOURCES "src/*.cpp")
list(APPEND SOURCES "main.cpp")

add_executable(main ${SOURCES})

target_link_options(main PRIVATE -static)

target_link_libraries(main PRIVATE
    # Networking
    ws2_32
    wsock32
    
    # System / Shell
    shell32
    wtsapi32
    uuid
    
    # Windows UI / Graphics
    gdi32
    gdiplus
    dwmapi
    ole32
    oleaut32
    d3d11
    dxgi
    
    # Media Foundation (Audio/Video/Webcam)
    mf
    mfplat
    mfreadwrite
    mfuuid
    windowscodecs
    strmiids
    quartz
)