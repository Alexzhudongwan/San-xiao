# ============================================================================
# Home Coming: Candy Master — 三消游戏Demo
# CMake 3.20+ · C++17 · Cocos2d-x 4.0 · SQLite3
# 平台: Windows (MSVC) / iOS (Xcode) / Android (NDK Clang)
# ============================================================================

cmake_minimum_required(VERSION 3.20)

project(HomeComingCandyMaster
    VERSION  1.0.0
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# 全局属性
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD          17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS        OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------------------------------------------------------------------
# Cocos2d-x 根路径
# ---------------------------------------------------------------------------
set(COCOS2D_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/cocos2d" CACHE PATH "Cocos2d-x root")

# ---------------------------------------------------------------------------
# 加载 Cocos2d-x 官方 CMake 模块（自动管理 external 第三方库）
# ---------------------------------------------------------------------------
set(CMAKE_MODULE_PATH "${COCOS2D_ROOT}/cmake/Modules")
include(CocosBuildSet)

# 禁用 Lua 绑定（Demo 不需要）
set(BUILD_LUA_LIBS OFF CACHE BOOL "" FORCE)

# 禁用不需要的外部库（三消游戏不需要物理/导航/网络/音频）
set(BUILD_EXT_BULLET     OFF CACHE BOOL "" FORCE)
set(BUILD_EXT_RECAST     OFF CACHE BOOL "" FORCE)
set(BUILD_EXT_BOX2D      OFF CACHE BOOL "" FORCE)
set(BUILD_EXT_OPENSSL    OFF CACHE BOOL "" FORCE)
set(BUILD_EXT_UV         OFF CACHE BOOL "" FORCE)
set(BUILD_EXT_WEBSOCKETS OFF CACHE BOOL "" FORCE)
set(BUILD_EXT_CURL       OFF CACHE BOOL "" FORCE)
# chipmunk 和 unzip 保持 ON — extensions 需要其头文件
set(BUILD_EXT_CHIPMUNK   ON  CACHE BOOL "" FORCE)
set(BUILD_EXT_UNZIP      ON  CACHE BOOL "" FORCE)

# 禁用 extensions（物理节点、资产管理器等不需要的扩展）
set(BUILD_EXTENSIONS     OFF CACHE BOOL "" FORCE)

# ---------------------------------------------------------------------------
# 构建 Cocos2d-x 引擎（官方 external 库自动链接）
# COCOS2DX_ROOT_PATH 必须指向 cocos2d/ 根目录，cocos/CMakeLists.txt 需要它定位 external/
# ---------------------------------------------------------------------------
set(COCOS2DX_ROOT_PATH "${COCOS2D_ROOT}")
set(ENGINE_BINARY_PATH "${CMAKE_BINARY_DIR}/engine")
add_subdirectory("${COCOS2D_ROOT}/cocos" "${ENGINE_BINARY_PATH}/cocos")

# 禁用 cocos2d 引擎中不需要的模块（减少链接符号依赖）
target_compile_definitions(cocos2d PRIVATE
    CC_USE_PHYSICS=0
    CC_USE_3D_PHYSICS=0
    CC_USE_NAVMESH=0
)

# ---------------------------------------------------------------------------
# 项目源文件收集
# ---------------------------------------------------------------------------
file(GLOB_RECURSE SRC_APPLICATION
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Application/*.cpp"
)
file(GLOB_RECURSE SRC_GAME_LOGIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/GameLogic/*.cpp"
)
file(GLOB_RECURSE SRC_ENGINE_WRAPPER
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/EngineWrapper/*.cpp"
)
file(GLOB_RECURSE SRC_UI
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/UI/*.cpp"
)
file(GLOB_RECURSE SRC_DATABASE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Database/*.cpp"
)
file(GLOB_RECURSE SRC_AUDIO
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Audio/*.cpp"
)

set(ALL_SOURCES
    ${SRC_APPLICATION}
    ${SRC_GAME_LOGIC}
    ${SRC_ENGINE_WRAPPER}
    ${SRC_UI}
    ${SRC_DATABASE}
    ${SRC_AUDIO}
)

# ---------------------------------------------------------------------------
# 编译选项 — MSVC
# ---------------------------------------------------------------------------
if(MSVC)
    add_compile_options(
        /W4
        /WX
        /utf-8
        /MP
        /wd4819   # 忽略非Unicode字符警告
        /wd4100   # 忽略未引用参数警告（cocos2d引擎头文件）
        /wd4201   # 忽略无名结构体（cocos2d引擎）
        /wd4244   # 忽略数据转换警告（cocos2d引擎）
        /wd4312   # 忽略指针截断警告（cocos2d引擎）
    )
    # 使用动态CRT（MD/MDd），与cocos2d引擎保持一致
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

    # 抑制部分预编译 external 库的静态 CRT 冲突警告
    add_link_options(/NODEFAULTLIB:LIBCMT /NODEFAULTLIB:LIBCMTD)
endif()

# ---------------------------------------------------------------------------
# 编译选项 — Clang (iOS / Android NDK)
# ---------------------------------------------------------------------------
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR CMAKE_CXX_COMPILER_ID MATCHES "AppleClang")
    add_compile_options(-Wall -Wextra -Werror)
endif()

# ---------------------------------------------------------------------------
# 目标定义
# ---------------------------------------------------------------------------
if(WIN32)
    add_executable(${PROJECT_NAME} WIN32 ${ALL_SOURCES})
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        PLATFORM_WINDOWS
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        CC_USE_PHYSICS=0
        CC_USE_3D_PHYSICS=0
        CC_USE_NAVMESH=0
    )

elseif(APPLE)
    add_library(${PROJECT_NAME} SHARED ${ALL_SOURCES})
    target_compile_definitions(${PROJECT_NAME} PRIVATE PLATFORM_IOS)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        FRAMEWORK TRUE
        MACOSX_FRAMEWORK_IDENTIFIER com.homecoming.candymaster
    )

elseif(ANDROID)
    add_library(${PROJECT_NAME} SHARED ${ALL_SOURCES})
    target_compile_definitions(${PROJECT_NAME} PRIVATE PLATFORM_ANDROID)
endif()

# ---------------------------------------------------------------------------
# 头文件搜索路径
# ---------------------------------------------------------------------------
target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Application"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/GameLogic"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/EngineWrapper"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/UI"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Database"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Audio"
    # Cocos2d-x 引擎头文件
    "${COCOS2D_ROOT}/cocos"
    "${COCOS2D_ROOT}/cocos/platform"
    "${COCOS2D_ROOT}/cocos/platform/win32"
)

# ---------------------------------------------------------------------------
# 链接 — cocos2d 引擎 + 官方 external 库
# ---------------------------------------------------------------------------
# 直接链接预编译的 GLEW 和 FreeType 库（解决 IMPORTED target 传播问题）
target_link_libraries(${PROJECT_NAME} PRIVATE
    cocos2d
    external
    "${COCOS2D_ROOT}/external/win32-specific/gles/prebuilt/glew32.lib"
    "${COCOS2D_ROOT}/external/freetype2/prebuilt/win32/freetype.lib"
)

# ---------------------------------------------------------------------------
# 后置构建：复制 Resources 目录
# ---------------------------------------------------------------------------
set(RESOURCES_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Resources")
set(RESOURCES_DST_DIR "$<TARGET_FILE_DIR:${PROJECT_NAME}>/Resources")

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${RESOURCES_DST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${RESOURCES_SRC_DIR}"
        "${RESOURCES_DST_DIR}"
    COMMENT "Copying Resources -> $<TARGET_FILE_DIR:${PROJECT_NAME}>/Resources"
)

# ---------------------------------------------------------------------------
# IDE 源文件分组
# ---------------------------------------------------------------------------
file(GLOB_RECURSE SRC_APP_H "${CMAKE_CURRENT_SOURCE_DIR}/Source/Application/*.h")
file(GLOB_RECURSE SRC_GL_H  "${CMAKE_CURRENT_SOURCE_DIR}/Source/GameLogic/*.h")
file(GLOB_RECURSE SRC_EW_H  "${CMAKE_CURRENT_SOURCE_DIR}/Source/EngineWrapper/*.h")
file(GLOB_RECURSE SRC_UI_H  "${CMAKE_CURRENT_SOURCE_DIR}/Source/UI/*.h")
file(GLOB_RECURSE SRC_DB_H  "${CMAKE_CURRENT_SOURCE_DIR}/Source/Database/*.h")

source_group("Application"    FILES ${SRC_APPLICATION} ${SRC_APP_H})
source_group("GameLogic"      FILES ${SRC_GAME_LOGIC}  ${SRC_GL_H})
source_group("EngineWrapper"  FILES ${SRC_ENGINE_WRAPPER} ${SRC_EW_H})
source_group("UI"             FILES ${SRC_UI}           ${SRC_UI_H})
source_group("Database"       FILES ${SRC_DATABASE}     ${SRC_DB_H})
source_group("Audio"          FILES ${SRC_AUDIO})

# ---------------------------------------------------------------------------
# 后置构建：复制运行时 DLL 到输出目录
# 官方 external 的 DLL 分散在不同子目录，逐个复制
# ---------------------------------------------------------------------------
set(DLL_DST "$<TARGET_FILE_DIR:${PROJECT_NAME}>/")

# GLEW DLL（OpenGL 扩展加载器）
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/gles/prebuilt/glew32.dll"
        "${DLL_DST}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/zlib/prebuilt/zlib1.dll"
        "${DLL_DST}"
    # OpenAL 音频库 DLL（AudioEngine 运行时依赖）
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/OpenalSoft/prebuilt/OpenAL32.dll"
        "${DLL_DST}"
    # MP3 解码 DLL（AudioEngine 链接依赖，即使只用 .ogg 也需此 DLL）
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/MP3Decoder/prebuilt/libmpg123.dll"
        "${DLL_DST}"
    # OGG Vorbis 音频解码 DLL（.ogg 音效播放依赖 — win32-specific 命名）
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/OggDecoder/prebuilt/libogg.dll"
        "${DLL_DST}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/OggDecoder/prebuilt/libvorbis.dll"
        "${DLL_DST}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win32-specific/OggDecoder/prebuilt/libvorbisfile.dll"
        "${DLL_DST}"
    # OGG Vorbis（win10-specific 命名，同时复制以防链接引用不同命名）
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win10-specific/OggDecoder/prebuilt/win32/ogg.dll"
        "${DLL_DST}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win10-specific/OggDecoder/prebuilt/win32/vorbis.dll"
        "${DLL_DST}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COCOS2D_ROOT}/external/win10-specific/OggDecoder/prebuilt/win32/vorbisfile.dll"
        "${DLL_DST}"
    COMMENT "Copying runtime DLLs (glew32, zlib1, OpenAL32, libmpg123, Ogg, Vorbis)"
)