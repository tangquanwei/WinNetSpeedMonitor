cmake_minimum_required(VERSION 3.20)

project(NetSpeedMonitor 
    VERSION 1.0.0
    DESCRIPTION "Windows 11 网络网速监控浮窗"
    LANGUAGES CXX
)

# C++ 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 静态链接 MSVC 运行时库
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Windows 设置
add_compile_definitions(
    UNICODE
    _UNICODE
)

# 源文件
set(SOURCES
    src/main_taskbar.cpp
    src/NetworkMonitor.cpp
    src/Config.cpp
)

# 头文件
set(HEADERS
    src/NetworkMonitor.h
    src/Config.h
    src/resource.h
)

# 资源文件
set(RESOURCES
    src/Resource.rc
)

# 创建 Windows GUI 应用程序
add_executable(${PROJECT_NAME} WIN32
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

# 链接库
target_link_libraries(${PROJECT_NAME} PRIVATE
    iphlpapi      # IP Helper API
    comctl32      # 通用控件
    user32
    gdi32
    shell32
    advapi32      # 注册表操作
    dwmapi        # DWM API
    ole32         # COM
)

# 设置输出目录
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/Debug"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/Release"
)

# Release 优化
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:/O2 /GL /Gy>
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
endif()

# 安装规则
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)
